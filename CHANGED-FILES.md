# AIPlaysAll: the files that differ from Pokémon Automation

What was added (A), changed (M) or removed (D) compared with Pokémon Automation's Arduino-Source at commit `743ac0d225d1d7a756d4b861e901c0fc4217eaee` ("run distortion augmentation on test UI (#1949)", `main` of 21 November 2026), the base of this code. The reasons are in [CHANGES.md](CHANGES.md).

The table counts every file on 2 January 2027: 5834 added, 1146 changed and 65 removed, 7045 in all. The changed ones include what was taken from Pokémon Automation since (CHANGES.md, section 1), and more than a third of the added ones are translations, pictures and other files of `Resources`. The lists after it have the files by name: first those of build 102 that are still there, by folder, then a list for each later change that touches Pokémon Automation's files.

The whole list of today, and the lines of each change: `git remote add upstream https://github.com/PokemonAutomation/Arduino-Source.git`, `git fetch upstream`, then `git diff --stat 743ac0d225d1d7a756d4b861e901c0fc4217eaee HEAD` (without `--stat` for the lines).

| Where | Added | Changed | Removed |
|---|---|---|---|
| `(top folder)` | 9 | 6 | 0 |
| `.azure-pipelines` | 0 | 2 | 0 |
| `.github` | 30 | 2 | 8 |
| `3rdParty-Core` | 2 | 0 | 2 |
| `3rdParty/FFmpeg-9.0` | 41 | 0 | 0 |
| `3rdParty/Monocypher-4.0.3` | 5 | 0 | 0 |
| `3rdParty/OpenH264-2.6` | 6 | 0 | 0 |
| `3rdParty/qdarkstyle` | 0 | 1 | 0 |
| `3rdParty/SDL3` | 0 | 8 | 0 |
| `3rdPartyBinaries` | 2 | 2 | 13 |
| `CodingAgentContext` | 0 | 2 | 0 |
| `Common` | 0 | 1 | 0 |
| `Common/Cpp` | 31 | 76 | 2 |
| `Common/PABotBase2` | 0 | 1 | 0 |
| `Common/Qt` | 2 | 9 | 0 |
| `docs` | 113 | 0 | 0 |
| `IconResource` | 3 | 6 | 0 |
| `mGBA` | 4 | 0 | 0 |
| `Mobile` | 104 | 0 | 0 |
| `SerialPrograms (build files)` | 0 | 2 | 0 |
| `SerialPrograms/BuildInstructions` | 0 | 5 | 0 |
| `SerialPrograms/cmake` | 4 | 3 | 0 |
| `SerialPrograms/FrameReplay` | 5 | 0 | 0 |
| `SerialPrograms/Scripts` | 88 | 5 | 0 |
| `SerialPrograms/Source (its own files)` | 0 | 3 | 0 |
| `SerialPrograms/Source/AIPlaysAll` | 927 | 0 | 0 |
| `SerialPrograms/Source/AIPlaysAll/Resources` | 2198 | 0 | 0 |
| `SerialPrograms/Source/CommonFramework` | 38 | 164 | 6 |
| `SerialPrograms/Source/CommonTools` | 9 | 44 | 0 |
| `SerialPrograms/Source/ComputerPrograms` | 0 | 3 | 0 |
| `SerialPrograms/Source/ControllerInput` | 2 | 6 | 0 |
| `SerialPrograms/Source/Controllers` | 24 | 29 | 0 |
| `SerialPrograms/Source/GameConsole` | 0 | 22 | 0 |
| `SerialPrograms/Source/Integrations` | 4 | 12 | 0 |
| `SerialPrograms/Source/Kernels` | 20 | 64 | 0 |
| `SerialPrograms/Source/ML` | 15 | 14 | 4 |
| `SerialPrograms/Source/NintendoSwitch` | 57 | 40 | 2 |
| `SerialPrograms/Source/Pokemon` | 195 | 16 | 0 |
| `SerialPrograms/Source/PokemonBDSP` | 623 | 40 | 20 |
| `SerialPrograms/Source/PythonBindings` | 0 | 2 | 0 |
| `SerialPrograms/Source/Tests` | 0 | 5 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonChampions` | 10 | 0 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonFRLG` | 245 | 88 | 4 |
| `SerialPrograms/Source/VideoGames/PokemonHome` | 13 | 31 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonLA` | 35 | 54 | 2 |
| `SerialPrograms/Source/VideoGames/PokemonLGPE` | 25 | 13 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonLZA` | 204 | 67 | 2 |
| `SerialPrograms/Source/VideoGames/PokemonPokopia` | 2 | 4 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonRSE` | 125 | 22 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonSV` | 70 | 158 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonSwSh` | 272 | 111 | 0 |
| `SerialPrograms/Source/VideoGames/ZeldaTotK` | 2 | 3 | 0 |
| `SerialPrograms/TesterPictures` | 10 | 0 | 0 |
| `SerialPrograms/Tools` | 230 | 0 | 0 |
| `Switch2Wireless` | 10 | 0 | 0 |
| `SwitchPi` | 6 | 0 | 0 |
| `SwitchWake` | 9 | 0 | 0 |
| `WiiU` | 5 | 0 | 0 |

## `(top folder)`

- M `.gitignore`
- A `CHANGES.md`
- A `CREDITS.md`
- A `GITHUB-SETUP.md`
- M `README.md`
- A `ROADMAP.md`
- A `SECURITY.md`

## `.github/workflows`

- D `.github/workflows/cpp-ci-python-bindings.yml`
- D `.github/workflows/cpp-ci-serial-programs-base.yml`
- D `.github/workflows/cpp-ci-serial-programs-mac-intel.yml`
- D `.github/workflows/cpp-ci-serial-programs-mac.yml`
- D `.github/workflows/cpp-ci-serial-programs-ubuntu-clang.yml`
- D `.github/workflows/cpp-ci-serial-programs-ubuntu-default.yml`
- D `.github/workflows/cpp-ci-serial-programs-windows-clang.yml`
- D `.github/workflows/cpp-ci-serial-programs-windows-default.yml`
- A `.github/workflows/aiplaysall-windows.yml`
- A `.github/workflows/aiplaysall-linux-mac.yml`

## `3rdParty/FFmpeg-9.0`

- A `3rdParty/FFmpeg-9.0/` (39 public headers of FFmpeg 9.0, `README.md`, `COPYING.LGPLv2.1`: to compile against the FFmpeg that Qt Multimedia ships, for the stream without OBS)

## `Common/Cpp`

- M `Common/Cpp/ColoredText.cpp`
- M `Common/Cpp/ColoredText.h`
- M `Common/Cpp/Concurrency/PeriodicRunner.cpp`
- A `Common/Cpp/Cryptography/SecretSeal.cpp`
- A `Common/Cpp/Cryptography/SecretSeal.h`
- M `Common/Cpp/ExpressionEvaluator.cpp`
- M `Common/Cpp/Filesystem/FileIO.cpp`
- M `Common/Cpp/ListenerSet.h`
- M `Common/Cpp/Logging/FileLogger.cpp`
- M `Common/Cpp/Logging/FileLogger.h`
- M `Common/Cpp/Logging/LastLogTracker.cpp`
- M `Common/Cpp/Options/StringOption.cpp`
- M `Common/Cpp/SerialConnection/SerialConnectionPOSIX.h`
- M `Common/Cpp/Sockets/ServerSocket_POSIX.cpp`
- M `Common/Cpp/Sockets/Sockets_Tests.cpp`

## `Common/Qt`

- M `Common/Qt/Options/FloatingPointWidget.cpp`
- M `Common/Qt/Options/SimpleIntegerWidget.cpp`

## `IconResource`

- M `IconResource/IconResource.rc`
- M `IconResource/SerialPrograms.appdata.xml`
- M `IconResource/SerialPrograms.desktop`
- M `IconResource/SerialPrograms.png`
- A `IconResource/aiplaysall-logo.png`
- A `IconResource/aiplaysall.ico`
- A `IconResource/aiplaysall.png`
- M `IconResource/icon.icns`
- M `IconResource/icon.ico`

## `SerialPrograms (build files)`

- M `SerialPrograms/CMakeLists.txt`

## `SerialPrograms/Scripts`

- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/README.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS-BULBASAUR.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS-SQUIRTLE.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_48_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_Gym_6_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCave_B1F_7_13_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_22_20_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_Gym_9_6_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_14_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_Gym_5_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FiveIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FourIsland_IcefallCave_1F_13_16_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FourIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_25_32_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_Gym_7_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_Exterior_11_7_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_PokemonCenter_1F_0_9_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_PokemonCenter_1F_13_12_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/LavenderTown_6_6_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/LavenderTown_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/MtEmber_Exterior_42_41_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/MtEmber_Summit_9_7_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/OneIsland_PokemonCenter_1F_5_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_6_8_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_PlayersHouse_2F_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_10_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_6_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_7_4_right.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_7_8_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_9_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PewterCity_Gym_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PewterCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_AgathasRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_BrunosRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_ChampionsRoom_6_19_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_LancesRoom_6_9_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_LoreleisRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PowerPlant_5_10_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route10_13_21_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route10_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route23_5_35_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route4_12_6_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route4_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SaffronCity_Gym_14_12_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SaffronCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SeafoamIslands_B4F_9_3_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SeafoamIslands_B4F_9_3_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SevenIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SixIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ThreeIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/TwoIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/VermilionCity_Gym_4_2_right.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/VermilionCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_26_27_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_Gym_2_3_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_Mart_4_3_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_PokemonCenter_1F_7_4_up.png`

## `SerialPrograms/Source/CommonFramework`

- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioOption.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/IO/AudioFileLoader.cpp`
- M `SerialPrograms/Source/CommonFramework/Exceptions/ProgramFinishedException.h`
- M `SerialPrograms/Source/CommonFramework/GlobalAutoPaths.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalAutoPaths.h`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.h`
- M `SerialPrograms/Source/CommonFramework/Globals.cpp`
- M `SerialPrograms/Source/CommonFramework/Globals.h`
- M `SerialPrograms/Source/CommonFramework/Logging/LoggerWindow.cpp`
- M `SerialPrograms/Source/CommonFramework/Logging/LoggerWindow.h`
- M `SerialPrograms/Source/CommonFramework/Main.cpp`
- M `SerialPrograms/Source/CommonFramework/Notifications/EventNotificationOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Notifications/EventNotificationOption.h`
- M `SerialPrograms/Source/CommonFramework/Notifications/ProgramNotifications.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/BoxOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/Environment/ThemeSelectorOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/Environment/ThemeSelectorOption.h`
- M `SerialPrograms/Source/CommonFramework/Options/QtWidget/WallpaperWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/QtWidget/WallpaperWidget.h`
- M `SerialPrograms/Source/CommonFramework/Options/WallpaperOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/OptionsPanelSession.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelDescriptor.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelDescriptor.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelSession.h`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/OptionsPanelWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelElements.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelListWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelListWidget.h`
- M `SerialPrograms/Source/CommonFramework/PersistentSettings.cpp`
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp`
- M `SerialPrograms/Source/CommonFramework/PersistentSettings.h`
- M `SerialPrograms/Source/CommonFramework/ProgramStats/StatsTracking.cpp`
- M `SerialPrograms/Source/CommonFramework/ProgramStats/StatsTracking.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryOption.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.cpp`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/DownloadThread.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ProgramMissingResourceTracker.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ProgramMissingResourceTracker.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ResourceDownload.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ResourceDownloadHelpers.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ResourceDownloadHelpers.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/SettingsResourceDownloadRow.cpp`
- M `SerialPrograms/Source/CommonFramework/StaticGlobals.cpp`
- M `SerialPrograms/Source/CommonFramework/Tools/FileDownloader.cpp`
- M `SerialPrograms/Source/CommonFramework/Tools/GlobalThreadPools.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6.5.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6.5.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/QFormatAggregator.cpp`
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.cpp`
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameQt.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameQt.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoPipelineOptions.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.h`
- D `SerialPrograms/Source/CommonFramework/Windows/ButtonDiagram.cpp`
- D `SerialPrograms/Source/CommonFramework/Windows/ButtonDiagram.h`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.h`

## `SerialPrograms/Source/CommonTools`

- M `SerialPrograms/Source/CommonTools/Async/InferenceRoutines.h`
- M `SerialPrograms/Source/CommonTools/Async/InferenceSession.cpp`
- M `SerialPrograms/Source/CommonTools/Audio/AudioPerSpectrumDetectorBase.cpp`
- M `SerialPrograms/Source/CommonTools/InferencePivots/VisualInferencePivot.cpp`
- M `SerialPrograms/Source/CommonTools/OCR/OCR_PaddleOCR.cpp`
- M `SerialPrograms/Source/CommonTools/OCR/OCR_RawTesseractOCR.cpp`
- M `SerialPrograms/Source/CommonTools/OCR/OCR_Tests.cpp`
- M `SerialPrograms/Source/CommonTools/Options/QtWidgets/StringSelectWidget.cpp`

## `SerialPrograms/Source/ComputerPrograms`

- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/ComputerPrograms/Framework/ComputerProgramSession.h`

## `SerialPrograms/Source/Controllers`

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`
- M `SerialPrograms/Source/Controllers/ControllerStateTable.cpp`
- M `SerialPrograms/Source/Controllers/StandardHid/StandardHid_Keyboard.cpp`
- M `SerialPrograms/Source/Controllers/SerialPort/SerialPABotBase.cpp`
- M `SerialPrograms/Source/Controllers/SerialPort/SerialPortPollerQt.cpp`, `SerialPortPollerQt.h`

## `SerialPrograms/Source/GameConsole`

- M `SerialPrograms/Source/GameConsole/ConsoleHandle.cpp`
- M `SerialPrograms/Source/GameConsole/ConsoleHandle.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsolePanelSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleSystemSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleSystemSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsolePanelSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleProgramSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleProgramSession.h`

## `SerialPrograms/Source/Integrations`

- M `SerialPrograms/Source/Integrations/DiscordSocial/DiscordSocial.cpp`
- M `SerialPrograms/Source/Integrations/DppIntegration/DppCommandHandler.cpp`

## `SerialPrograms/Source/ML`

- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRDetector.cpp`
- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRDetector.h`
- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.cpp`
- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.h`
- M `SerialPrograms/Source/ML/Models/ML_ONNXRuntimeHelpers.cpp`

## `SerialPrograms/Source/NintendoSwitch`

- A `SerialPrograms/Source/NintendoSwitch/DevPrograms/CaptureCardCalibration.cpp`
- A `SerialPrograms/Source/NintendoSwitch/DevPrograms/CaptureCardCalibration.h`
- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Panels.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_GameEntry.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_TurboMacro.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_TurboMacro.h`

## `SerialPrograms/Source/PanelLists.cpp`

- M `SerialPrograms/Source/PanelLists.cpp`

## `SerialPrograms/Source/PanelLists.h`

- M `SerialPrograms/Source/PanelLists.h`

## `SerialPrograms/Source/AIPlaysAll`

- A `SerialPrograms/Source/AIPlaysAll/ASSISTANT.md`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Agent.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Agent.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_AiService.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_BrowserLogin.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_BrowserLogin.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_ChatGpt.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_ChatGpt.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_ChatTools.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Claude.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Claude.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_GitHub.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_GitHub.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Http.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Http.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Models.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_OpenAi.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_OpenAi.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_OpenRouter.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_OpenRouter.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Panel.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Panel.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Play.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Play.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_SelfTest.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_SelfTest.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Service.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Service.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Settings.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Settings.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Tools.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Tools.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Workspace.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Workspace.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Calibrate.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Calibrate.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Ending.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Ending.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Engine.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_KnownGames.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_KnownGames.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Program.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Program.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Rounds.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Rounds.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Tries.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Tries.h`
- A `SerialPrograms/Source/AIPlaysAll/CAPTURE-CARDS.md`
- A `SerialPrograms/Source/AIPlaysAll/FIXES.md`
- A `SerialPrograms/Source/AIPlaysAll/ISSUES.md`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/PokeAPI-BSD-3-Clause.txt`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/README.txt`
- A `SerialPrograms/Source/AIPlaysAll/OTHERS.md`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_About.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_About.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Arknights.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Arknights.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsPlay.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsPlay.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsRecruit.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsRecruit.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AzurLane.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AzurLane.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AzurLaneCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AzurLanePlay.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AzurLanePlay.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ButtonMap.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ButtonMap.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CaptureCards.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CaptureCards.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CardColors.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CardColors.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Checkup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Checkup.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Firmware.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Firmware.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Gen3Wild.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Gen3Wild.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntLog.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntLog.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntOverview.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntOverview.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntPace.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_HuntPace.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_InstancePaths.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_InstancePaths.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Intro.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Intro.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinder.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinder.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinderKeyboard.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinderMap.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinderMap.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinderScreen.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_IslandFinderScreen.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_KeyboardState.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_KeyboardState.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LAMemory.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LAMemory.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedCrack.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedCrack.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedCrackPanel.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedCrack_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedFinder.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedFinder.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASpawnSearch.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASpawnSearch.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASpawns.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASpawns.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASpawnsTests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Language.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Language.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Logo.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Logo.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Macro.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Macro.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroShare.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroShare.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroSharePanel.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroSharePanel.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroSteps.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MacroSteps.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Twitch.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Twitch.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchStream.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchStream.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_OldSettings.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_OldSettings.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MonsterHunter.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MonsterHunter.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Packages.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Packages.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGame.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGame.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGamePlayer.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGamePlayer.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGamePretend.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ProgramList.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ProgramList.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_QuriousCrafting.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_QuriousCrafting.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_QuriousScreen.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_QuriousScreen.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ResetPictures.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ResetPictures.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SaveBackup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SaveBackup.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Scrub.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Scrub.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SettingsSearch.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SettingsSearch.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyClip.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyClip.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyFilter.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyFilter.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SpeciesTally.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SpeciesTally.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_WildHunt.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_WildHunt.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwShRngMonitor.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwShRngMonitor.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxes.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxes.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxesData.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchWake.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchWake.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SysBot.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SysBot.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TextFinder.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TextFinder.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Theme.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Theme.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Update.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Update.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-Regular.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-dark.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-dark@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-gray.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-gray@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-light.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-light@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-dark.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-dark@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-light.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-light@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/intro.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/PP-OCRv6_tiny_det.onnx`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/de.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/es.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/fr.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/ja.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/nl.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/zh.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/aiplaysall.qrc`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-Bold.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-Medium.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-SemiBold.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader16pt-Regular.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/computer.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/esp32-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/esp32s3-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-esp32.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-esp32s3.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-leonardo.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-pico.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-pico2.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-promicro.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-teensy.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-uno.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/pico-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/setup-bg.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/switch-gg.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/switch.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/shell.qss`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-esp32.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-esp32s3.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-pico.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/widgets.qss`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arknights-maps.txt`, `Resources/lang/*/arknights-ai.json`, `arknights-operators.json`, `arknights-script.json`, `arknights-workshop.json`, `discord-live-log.json`, `endfield.json`, `phone-game-window.json`, `docs/ARKNIGHTS-SCRIPTS.md` (27 December 2026)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/arknights-plans.json` (28 December 2026)
- A `SerialPrograms/Source/AIPlaysAll/Licenses/Arknights-Tile-Pos-MIT.txt`
- A `SerialPrograms/Source/AIPlaysAll/Tools/TutorialFilms.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Tools/make_films.sh`
- A `SerialPrograms/Source/AIPlaysAll/Tools/tutorial_audio.py`

## `SerialPrograms/Source/PokemonBDSP`

- M `SerialPrograms/Source/PokemonBDSP/Inference/ShinyDetection/PokemonBDSP_ShinyEncounterDetector.cpp`
- M `SerialPrograms/Source/PokemonBDSP/PokemonBDSP_Panels.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Programs/RngManipulation/PokemonBDSP_IntroSeedFinder.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_LegendaryReset.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_LegendaryReset.h`
- M `SerialPrograms/Source/PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_StarterReset.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Programs/ShinyHunting/PokemonBDSP_StarterReset.h`

## `SerialPrograms/Source/Tests`

- M `SerialPrograms/Source/Tests/CommandLineTests.h`
- M `SerialPrograms/Source/Tests/ImageUnitTest.h`

## `SerialPrograms/Source/VideoGames/PokemonFRLG`

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Box/PokemonFRLG_PcScreenReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Box/PokemonFRLG_PcScreenReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_ItemListReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_ItemListReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_MoneyBoxReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_MoneyBoxReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_NamingScreenDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_NamingScreenDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_OptionMenuReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_OptionMenuReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SaveCardReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SaveCardReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryKindReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryKindReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachScreenReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachScreenReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachTextReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TrainerCardDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BallReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BallReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleFlashWatcher.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleFlashWatcher.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleHpBarReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleHpBarReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleScreenDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleScreenDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleTextBoxDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleTextBoxDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_PokemonSpriteReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinySymbolDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_SlotMachineData.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_SlotReelReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_SlotReelReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_TypeReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_TypeReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Overworld/PokemonFRLG_PokemonCenterFloorReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Overworld/PokemonFRLG_PokemonCenterFloorReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Navigation.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBoxScan.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBoxes.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBump.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCoins.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollection.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollection.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollectionText.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryData.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFerryTalk.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFishing.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMapsData.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemoryTest.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNameMark.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNameMark.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlaceList.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRefusedMove.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySafari.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySceneText.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySceneText.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySlowSteps.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySmallRoom.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySpareHp.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTextLines.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTextLines.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTimes.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTimes.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryXItems.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxNamer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxNamer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeAdvice.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeAdvice.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeElevator.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeRoutines.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeRoutines.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggBreeder.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggBreeder.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggBreeder_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggBreeder_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggSession.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggSession.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EliteFourFarmer.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EvTrainer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainerTeam.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainerTeam.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallengeSession.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallengeSession.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge_Data.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_PickupFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineFarmer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineFarmer_Notes.md`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineLogic.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineRng.cpp` (28 December 2026, not counted in the table above)
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineRng.h` (the same)
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineSession.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineSession.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachine_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachine_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerSession.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerSession.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerTrainer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerTrainer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerTrainer_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_VsSeekerTrainer_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_BlindNavigation.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngCalibration.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngFishing.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngFishing.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngFishing_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngFishing_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngLoop_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngLoop_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngMessages.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngMessages.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngNavigation.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngParity.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngParity.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlan.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlan.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTestTargets.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTestTargets.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SeedsDatabase.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SeedsDatabase.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_StaticRng.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdFinder.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdFinder.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdTiming.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdTiming.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdTiming_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_TrainerIdTiming_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GiftReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GiftReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryRunAway.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryRunAway.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_PrizeCornerReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_PrizeCornerReset.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GoalsAndCatches.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GoalsAndCatches.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_HuntSpecies.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_HuntSpecies.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_HuntWalk.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_HuntWalk.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_RockSmashSpots.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_RockSmashSpots.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SafariSpots.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SafariSpots.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-RockSmash.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-RockSmash.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SafariZone.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SafariZone.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Fishing.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Fishing.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Overworld.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Overworld.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_RepelSpots.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_RepelSpots.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Repel.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Repel.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SweetScent.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SweetScent.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SpeciesTally.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SpeciesTally.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SummaryReport.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SummaryReport.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_WildHunt.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_WildHunt.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/TestPrograms/PokemonFRLG_InputTimingTest.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/TestPrograms/PokemonFRLG_InputTimingTest.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleMenuNavigation.cpp`

## `SerialPrograms/Source/VideoGames/PokemonHome`

- M `SerialPrograms/Source/VideoGames/PokemonHome/PokemonHome_Panels.cpp`

## `SerialPrograms/Source/VideoGames/PokemonLA`

- M `SerialPrograms/Source/VideoGames/PokemonLA/Options/PokemonLA_CustomPathTable.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Options/PokemonLA_CustomPathTable.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/PokemonLA_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/PokemonLA_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/Farming/PokemonLA_DistortionFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/Farming/PokemonLA_DistortionFarmer.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_AdvanceSpot.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_AdvanceSpot.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_ArceusFight.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_ArceusFight.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_EnamorusReset.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_EnamorusReset.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_HisuiRibbon.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_HisuiRibbon.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_RamanasIslandCombee.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/General/PokemonLA_RamanasIslandCombee.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.h`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPictureTests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_AlphaSneaselHunter.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_AlphaSneaselHunter.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_BurmyFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_BurmyFinder.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_CrobatFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_CrobatFinder.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_FroslassFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_FroslassFinder.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_GalladeFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_GalladeFinder.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_PostMMOSpawnReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_PostMMOSpawnReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_ShinyHunt-CustomPath.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_ShinyHunt-FlagPin.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_ShinyHunt-FlagPin.h`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_UnownFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/ShinyHunting/PokemonLA_UnownFinder.h`

## `SerialPrograms/Source/VideoGames/PokemonLGPE`

- M `SerialPrograms/Source/VideoGames/PokemonLGPE/PokemonLGPE_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_AlolanTrade.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_AlolanTrade.h`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_FossilRevival.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_FossilRevival.h`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_GiftReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_GiftReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_LegendaryReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_LegendaryReset.h`

## `SerialPrograms/Source/VideoGames/PokemonLZA`

- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_FastTravelNavigation.cpp`

## `SerialPrograms/Source/VideoGames/PokemonPokopia`

- M `SerialPrograms/Source/VideoGames/PokemonPokopia/PokemonPokopia_Panels.cpp`

## `SerialPrograms/Source/VideoGames/PokemonRSE`

- M `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_FishingDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_FishingDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_DrawnScreens_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_DrawnScreens_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_EggSummaryReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_EggSummaryReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_FoeNameReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_FoeNameReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_FieldSteps.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_LeaveBattle.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_LeaveBattle.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_ResetWait.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_ResetWait.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Navigation.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Navigation.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Settings.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Settings.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryData.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainer.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainerDataRS.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainerMapsDataRS.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LightBallFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LightBallFarmer.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LightBallLogic.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LightBallLogic.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHuntRoute.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHuntRoute.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHuntSession.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHuntSession.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_GoalsAndCatches.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_GoalsAndCatches.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_HuntRouteCheck.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerLogic.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerLogic.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerMapsData.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerMapsDataRS.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerReset.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerReset.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RockSmashRoute.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RockSmashRoute.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-RockSmash.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-RockSmash.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_AudioStarterReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_AudioStarterReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_GiftReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_GiftReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_LegendaryReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_LegendaryReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_LegendaryRunAway-Emerald.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_LegendaryRunAway-Emerald.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Deoxys.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Deoxys.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Mew.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Mew.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_WildHunt.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_WildHunt.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_StarterReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_StarterReset.h`

## `SerialPrograms/Source/VideoGames/PokemonSV`

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogArrowDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`

## `SerialPrograms/Source/VideoGames/PokemonSwSh`

- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_CaughtScreen.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DateSpamFarmers/PokemonSwSh_DateSpam-PokeJobsFarmer.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_CramomaticRNG.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_CramomaticRNG.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_DailyHighlightRNG.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_SeedFinder.cpp`

## `SerialPrograms/Source/VideoGames/ZeldaTotK`

- M `SerialPrograms/Source/VideoGames/ZeldaTotK/ZeldaTotK_Panels.cpp`

## `SerialPrograms/cmake`

- M `SerialPrograms/cmake/SourceFiles.cmake`

## The emulator mGBA (after build 102, experimental)

Not counted in the table above. Taken from dayfine's fork (MIT); see [mGBA/README.md](mGBA/README.md).

- A `mGBA/` (`bridge.lua`, `bridge_test.lua`, `PROTOCOL.md`, `README.md`)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_FrlgMemory.*` (FRLG read from the game's memory, 3 December 2026; also `READ` in `bridge.lua` and the MgbaLink files, and `PokemonFRLG_ClaudePlays.cpp`)
- A `SerialPrograms/Source/AIPlaysAll/Licenses/dayfine-MIT-License.txt`
- A `SerialPrograms/Source/Controllers/MgbaLink/` (18 files)
- A `SerialPrograms/Source/NintendoSwitch/Controllers/MgbaLink/` (10 files)
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.*`, `VideoSource_MgbaLink_Tests.*`
- M `SerialPrograms/Source/Controllers/ControllerTypes.h`, `ControllerTypeStrings.cpp`, `ControllerSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceDescriptor.h`, `VideoSourceOption.cpp`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Settings.cpp`, `PokemonFRLG_Settings.h`

## The FRLG AutoStory on its own in the built-in mGBA (26 December 2026)

- A `Common/Cpp/Concurrency/VirtualClock.cpp`, `VirtualClock.h`, `VirtualClock_Tests.cpp`, `VirtualClock_Tests.h`
- M `Common/Cpp/Time.cpp`, `Time.h`
- M `Common/Cpp/Concurrency/ConditionVariable.h`, `Backends/ThreadPool_Default.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_StoryRun.cpp`, `AIPlaysAll_StoryRun.h` (`--play-story`)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_StoryProgress.cpp`, `AIPlaysAll_StoryProgress.h` (`story_moment()`)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_MgbaBuiltIn.h`, `AIPlaysAll_MgbaCore.cpp`, `AIPlaysAll_MgbaCore.h`, `AIPlaysAll_InstancePaths.cpp`, `AIPlaysAll_InstancePaths.h`
- M `SerialPrograms/Source/Controllers/MgbaLink/MgbaLink_Connection.cpp`, `MgbaLink_Connection.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.cpp`, `VideoSource_MgbaLink.h`
- M `SerialPrograms/Source/CommonFramework/Main.cpp`, `ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`

## FRLG: a shiny is known by its colors too (25 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinyColorReader.cpp`, `PokemonFRLG_ShinyColorReader.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/frlg-shiny-colors.json`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Navigation.cpp` (`handle_encounter()`), `PokemonFRLG_Settings.cpp`, `PokemonFRLG_Settings.h`, `PokemonFRLG_Tests.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## FRLG RNG: advice when nothing matches (after build 102)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngDisplays.cpp`, `PokemonFRLG_RngDisplays.h`
- M `.../RngManipulation/PokemonFRLG_StarterRng.h` (Find the target myself, 5 December 2026)
- M `.../RngManipulation/PokemonFRLG_StaticRng.h`, `PokemonFRLG_GiftRng.h` (Find the target myself, 7 December 2026)
- M `.../RngManipulation/PokemonFRLG_GiftRng.cpp`, `PokemonFRLG_StarterRng.cpp`, `PokemonFRLG_WildRng.cpp`, `PokemonFRLG_RoamingLegendaryRng.cpp`, `PokemonFRLG_EggRng.cpp`

## More room around a line of text for the text reader (23 December 2026)

- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.cpp` (`crop_to_text_region_with_padding()`)
- M `SerialPrograms/Source/VideoGames/PokemonHome/Inference/PokemonHome_SummaryReader.cpp` (one test left out)

## A program without a video input takes the card of the setup page (after build 118)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `VideoSourceOption.h`, `UI/VideoSourceSelectorWidget.cpp`

## A program without a controller or audio input takes those of the setup page; downloads at the first start (after build 118)

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioSession.cpp`, `AudioOption.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/SettingsResourceDownloadTable.cpp`, `SettingsResourceDownloadTable.h`

## A program keeps "None" for video or audio only when it was picked by hand (after build 149)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceOption.cpp`, `VideoSourceOption.h`, `VideoSession.cpp`, `VideoSession.h`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioOption.cpp`, `AudioOption.h`, `AudioSession.cpp`
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`

## Closing and updating while a program runs (23 December 2026)

- M `SerialPrograms/Source/Integrations/DiscordWebhook.cpp`, `DiscordWebhook.h` (`finish_and_stop()`; `stop()` ends the message that is being sent before it waits for the queue)
- M `SerialPrograms/Source/CommonFramework/Main.cpp` (calls it before the `QApplication` goes; the process ends, whatever hangs after that)

## A window on this computer as the video input (23 December 2026)

- M `.github/workflows/aiplaysall-windows.yml` (the step "Window test")
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceDescriptor.cpp`, `VideoSourceDescriptor.h`, `VideoSourceOption.cpp`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Main.cpp` (`--window-test`)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`

## Legends: Arceus: which ride is which (28 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonLA/Inference/PokemonLA_MountDetector.cpp`, `PokemonLA_MountDetector.h` (with tests)
- M `SerialPrograms/Source/VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.cpp`, `SerialPrograms/Source/VideoGames/PokemonLA/PokemonLA_Tests.cpp`

## The AutoStory of Legends: Z-A (experimental, 23 December 2026)

Not counted in the table above. Taken from dayfine's fork (MIT, [pull request #644 there](https://github.com/dayfine/Arduino-Source/pull/644)); see [CREDITS.md](CREDITS.md).

- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/AutoStory/`, `Programs/PokemonLZA_BallThrow.*`, `Programs/PokemonLZA_LockOnSweep.*`, `Inference/Battles/PokemonLZA_BattleHudDetectors.*`, `Inference/Map/PokemonLZA_MapPinReader.*`, `PokemonLZA_MapPoint.h`, `PokemonLZA_MinimapMatch*` and 24 files in `Inference/` (the readers of the story's screens and their tests)
- A `SerialPrograms/Source/Pokemon/AutoStory/` (`Data/`, `Engine/`, `Options/`, `Testing/`, `Types/`, `Pokemon_StoryFailure.h`, `Pokemon_StoryLog*`, `Pokemon_AutoStory_Tests.h`)
- A `SerialPrograms/Source/CommonTools/ScreenEvents/`, `CommonTools/ScreenMachine/`, `Common/Cpp/Json/JsonTools_Tests.*`, `NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.*`, `NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_SystemKeyboardTyping.*`, `SerialPrograms/cmake/EmbedTextFiles.cmake`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`, `PokemonLZA_Tests.cpp`, `Inference/PokemonLZA_DialogDetector.cpp`, `PokemonLZA_DialogDetector.h`, `Programs/PokemonLZA_GameEntry.h`, `Programs/Farming/PokemonLZA_InPlaceCatcher.cpp` (the sweep of the camera is in `LockOnSweep` now)
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_TrainerBattle.cpp`, `PokemonLZA_TrainerBattle.h` (`set_alternate_ties()`, off by default), `Programs/PokemonLZA_FastTravelNavigation.cpp` (a list shorter than a page), `Common/Cpp/Filesystem/Filesystem.cpp` (`list_directory()`)
- M `SerialPrograms/Source/NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_KeyboardCodeEntry.h`, `ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/CMakeLists.txt`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (dayfine's frames for the tests)
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/MysteryGift/`, `Inference/PokemonLZA_MysteryGiftScreens.*` (the free Vivillon, 27 December 2026), `Inference/PokemonLZA_GiftCodeKeyboard.*` (gift codes, 2 January 2027)
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Options/PokemonLZA_RouteTable.*`, `Programs/PokemonLZA_RouteRunner.*`, `Programs/PokemonLZA_CatchFight.*`, `Programs/PokemonLZA_PartySelection.*`, `Programs/PokemonLZA_Programs_Tests.*`, `Programs/Farming/PokemonLZA_FlavorPowerMatching.*`, `Programs/NonShinyHunting/PokemonLZA_SameRatings.*`, `Programs/ShinyHunting/PokemonLZA_ShinyHunt_OwnRoute.*`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`, `PokemonLZA_Tests.cpp`, `Options/PokemonLZA_DonutBerriesOption.*`, `Programs/Farming/PokemonLZA_DonutMaker.*`, `Programs/Farming/PokemonLZA_RestaurantFarmer.*`, `Programs/NonShinyHunting/PokemonLZA_StatsReset.*`, `Programs/ShinyHunting/PokemonLZA_BeldumHunter.cpp`, `PokemonLZA_ShinyHunt_HyperspaceHunter.cpp`, `PokemonLZA_ShuttleRun.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Farming/PokemonLZA_RoyaleFarmer.*`, `PokemonLZA_RoyaleRun.*`, `PokemonLZA_RoyaleRun_Tests.*`, `Programs/NonShinyHunting/PokemonLZA_NewSpeciesFinder.*`, `PokemonLZA_NewSpeciesSearch.*`, `PokemonLZA_NewSpeciesSearch_Tests.*`, `Programs/MysteryGift/PokemonLZA_ClaimVivillonProfiles.*`, `PokemonLZA_ProfileClaims.*`, `PokemonLZA_ProfileClaims_Tests.*`, `Inference/PokemonLZA_LockTargetPlate.*` (Royale, new species and the Vivillon for each user, 27 December 2026)

## The AutoStory of Sword and Shield (experimental, 24 December 2026)

Not counted in the table above. Written anew from dayfine's [GamePilot](https://github.com/dayfine/GamePilot) (MIT); see [CREDITS.md](CREDITS.md).

- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/AutoStory/`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`, `PokemonSwSh_Tests.cpp`, `SerialPrograms/CMakeLists.txt`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (dayfine's frames for the tests)

## Follow the Story of Legends: Z-A (experimental, 23 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Pilot/`, `Inference/Map/PokemonLZA_MinimapReader.*`, `PokemonLZA_MissionMarkerReader.*`, `PokemonLZA_TrackedMissionReader.*`, `PokemonLZA_PilotReaders_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`, `PokemonLZA_Tests.cpp`, `Inference/PokemonLZA_Inference_Tests.h`, `Programs/AutoStory/PokemonLZA_AutoStory.*`, `PokemonLZA_AutoStoryConsoleBackend.*` (three functions public), `SerialPrograms/cmake/SourceFiles.cmake`

## Follow the Story of Legends: Z-A knows Main Missions 4 to 42 (experimental, 29 December 2026)

- A `SerialPrograms/Tools/LZAStoryGen/`, `.github/workflows/lza-storygen.yml`
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Pilot/CityData/`, `StoryPlan/`, `PokemonLZA_LumioseMap.*`, `PokemonLZA_StoryPlan.*`, `PokemonLZA_StoryGuide.*`, `PokemonLZA_WayWalk.*`, `PokemonLZA_PilotLumiose.*`, `PokemonLZA_Lumiose_Tests.*`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Tests.cpp`, `Programs/AutoStory/PokemonLZA_AutoStory.cpp`, `Programs/AutoStory/Actions/PokemonLZA_AutoStoryCatches.*`, `Programs/PokemonLZA_CatchFight.*`, `Programs/PokemonLZA_Programs_Tests.cpp`, `Programs/NonShinyHunting/PokemonLZA_StatsReset.cpp`, `Programs/Pilot/PokemonLZA_CityMap.*`, `PokemonLZA_FollowStory.*`, `PokemonLZA_MenuMemory.*`, `PokemonLZA_MissionWalk.*`, `PokemonLZA_PilotConsole.*`, `PokemonLZA_StoryPilot.*`
- M `SerialPrograms/CMakeLists.txt` (the two data files), `SerialPrograms/cmake/SourceFiles.cmake`

## Auto Story: Mega Dimension of Legends: Z-A (experimental, 1 January 2027)

- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_MegaDimension.*`, `PokemonLZA_PortalConsole.*`, `PokemonLZA_SurveyTrip.*`, `PokemonLZA_StoryPilotPortals.cpp`, `PokemonLZA_PilotLumiosePortals.cpp`, `PokemonLZA_HyperspaceSurvey.*`, `PokemonLZA_HyperspaceSurvey_Tests.*`, `PokemonLZA_HyperspaceConsole.*`, `StoryPlan/mega-dimension.json`
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_DonutMaking.*`, `PokemonLZA_DonutMaking_Tests.*`, `Inference/PokemonLZA_SurveyReader.*`, `PokemonLZA_SurveyReader_Tests.*`, `Inference/Map/PokemonLZA_DistortionReader.*`, `PokemonLZA_DistortionReader_Tests.*`, `docs/LZA-MEGA-DIMENSION.md`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Farming/PokemonLZA_DonutMaker.*` (upstream's: its steps in the hotel are in `PokemonLZA_DonutMaking` now), `PokemonLZA_DonutBerrySession.cpp` (upstream's: it stops looking for a berry after 60 pages; a list shorter than a page kept it going for ever), `PokemonLZA_Panels.cpp`, `PokemonLZA_Tests.cpp`, the files of *Follow the Story* in `Programs/Pilot/`
- M `SerialPrograms/Tools/LZAStoryGen/`, `.github/workflows/lza-storygen.yml`, `SerialPrograms/cmake/SourceFiles.cmake`

## Start with no controller says that none is chosen, not "Incompatible Controller (none)" (5 December 2026)

- M `SerialPrograms/Source/Controllers/Controller.cpp`

## Start waits for a board that is still connecting (21 December 2026)

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `ControllerSession.h`, `Controller.cpp`, `NullController.h`
- M `SerialPrograms/Source/GameConsole/ConsoleHandle.cpp`, `Framework/ConsoleProgramSession.cpp`, `Framework/MultiConsoleProgramSession.cpp`
- A `SerialPrograms/Source/Controllers/ControllerSession_Tests.cpp`, `ControllerSession_Tests.h` (in `ComputerPrograms_UnitTestRunner.cpp`)

## The console does not take the buttons of a board that answers (25 December 2026)

- M `SerialPrograms/Source/Controllers/PABotBase2/PABotBase2_CommandQueueManager.cpp`, `PABotBase2_CommandQueueManager.h`, `PABotBase2_DeviceHandle.cpp`, `PABotBase2_DeviceHandle.h`, `PABotBase2_Connection.cpp`, `PABotBase2_Connection.h` (`progress()`, `last_message()`, `button_progress()`)
- M `SerialPrograms/Source/Controllers/ControllerConnection.h`, `ControllerSession.cpp`, `ControllerSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.cpp`, `MultiConsoleProgramSession.cpp` (`AIPlaysAll::ButtonWatch`)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## A graphics card that goes away in the middle of a run (1 January 2027)

- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp` (`AIPlaysAll::GraphicsWatch`)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Help after an error, in plain words (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ErrorHelp.cpp`, `AIPlaysAll_ErrorHelp.h`, `AIPlaysAll_ErrorPictures.cpp`, `AIPlaysAll_ErrorPictures.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_PcAlert.cpp`, `AIPlaysAll_Discord.cpp`, `AIPlaysAll_TestLog.cpp`
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp` (`AIPlaysAll::note_failure()`), `SerialPrograms/Source/CommonFramework/Notifications/ProgramNotifications.cpp` (*What you can do*)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/error-help.json`; D `console-refuses-board.json`, `error-card-emulator.json`, `error-card-sound-port.json`, `frlg-rng-dec26.json` and `graphics-card.json` there (their texts are in the help now)
- M `.github/scripts/check_translations.py` (`tr_later()`), `docs/QUICKSTART.md`, `docs/HARDWARE-TESTS.md`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A Pico on a USB-to-serial adapter: solder its pins. M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ErrorHelp.cpp`, `AIPlaysAll_ConsoleGuide.cpp`; A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/pico-solder.json`

## A board that comes loose from the computer in the middle of a run (26 December 2026)

- M `SerialPrograms/Source/Controllers/ControllerConnection.h`, `PABotBase2/PABotBase2_Connection.cpp` (`button_progress()`), `PABotBase2/PABotBase2_DeviceHandle_Tests.cpp`
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp` (the stream while a program waits for its board)
- M `Common/PABotBase2/ReliableConnectionLayer/PABotBase2CC_ReliableStreamConnection.cpp` (Stop while a send waits)
- M `Common/Cpp/SerialConnection/SerialConnectionWinAPI.h` (the handle is closed once)

## Two installations, two boards: each its own COM port (7 December 2026)

- M `SerialPrograms/Source/Controllers/PABotBase2/SerialPABotBase2_Connection.cpp`, `SerialPABotBase2_Connection.h`

## Two small fixes from open pull requests of Pokémon Automation (23 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/PokemonSwSh_MenuNavigation.cpp` (#1990)
- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `PABotBase2/PABotBase2_Connection.cpp` (#2111)

## Text reader: only characters of the game's language (25 December 2026)

- Pokémon Automation's #2199, fitted into this fork's version:
- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.cpp`, `.h` (`is_model_available()` takes the place of `language_available()`, `ensure_downloaded()` takes a language group, `decode_CTC()` keeps the confidence; `detect_and_recognize()` is public, for Qurious Crafting of Monster Hunter Rise)
- M `SerialPrograms/Source/CommonTools/OCR/OCR_PaddleOCR.cpp`
- As it is there: `ML_PaddleOCRRecognizer.cpp`, `.h`, `OCR_PaddleOCR.h`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (the commit of Packages)

## Seventeen fixes of Pokémon Automation (25 December 2026)

- As they are there: #2177, #2179, #2181, #2182, #2188, #2190, #2194 to #2198, #2200, #2201, #2202 (with this fork's `has_solid_square()` kept), #2205, #2214 and #2221; so these files differ no more than before

## Nine pull requests of Pokémon Automation (24 December 2026)

- As they are there: #2145, #2146, #2147 (without `DeviceDropdownAliases.cpp`), #2148, #2133, #2159, #2162, #2178 and, still open there, #2154; so these files differ no more than before
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_PhoneUsb.cpp`, `AIPlaysAll_SelfTest.cpp`, `AIPlaysAll_TestLog.cpp`, `AIPlaysAll_Updater.cpp` (miniz 3.1.2)
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (the pin of CommandLineTests)

## mGBA built into the program (8 December 2026)

- M `SerialPrograms/CMakeLists.txt` (links libmgba), A `SerialPrograms/cmake/Mgba.cmake`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceDescriptor.h`, `VideoSourceOption.cpp`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Main.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`

## Game Boy and Game Boy Color games in the built-in mGBA (23 December 2026)

- M `SerialPrograms/CMakeLists.txt` (a comment)
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.cpp`, `VideoSource_MgbaLink.h`, `VideoSource_MgbaLink_Tests.cpp`
- M `SerialPrograms/Source/PanelLists.cpp` (two tiles)

## Repairs for new screens of Pokémon GO without a new build (26 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Recognition.cpp`, `AIPlaysAll_Recognition.h`, `AIPlaysAll_RecognitionFetch.cpp`, `AIPlaysAll_RecognitionFetch.h`, `AIPlaysAll_RecognitionTry.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoRepairs.cpp`, `AIPlaysAll_PokemonGoRepairs.h`, `AIPlaysAll_PokemonGoRepairsCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/recognition/pokemon-go.json`, `Resources/lang/*/recognition-repairs.json`, `Mobile/tests/fixtures/recognition_cases.json`
- A `.github/workflows/aiplaysall-recognition.yml`, `.github/scripts/check_recognition.py`, `.github/scripts/publish_recognition.sh`, `docs/RECOGNITION.md`
- M `SerialPrograms/Source/CommonFramework/Main.cpp` (`--recognition-try`)

## A tile for Dragon Quest Monsters 4 (25 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DragonQuestMonsters.cpp`, `AIPlaysAll_DragonQuestMonsters.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/dragon-quest-monsters.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ResetPictures.cpp`, `AIPlaysAll_ResetPictures.h`, `AIPlaysAll_Home.cpp`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`
- M `SerialPrograms/Source/PanelLists.cpp` (one tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## A tile for Splatoon Raiders (25 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SplatoonRaiders.cpp`, `AIPlaysAll_SplatoonRaiders.h`, `AIPlaysAll_SplatoonRaidersScreen.cpp`, `AIPlaysAll_SplatoonRaidersScreen.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/splatoon-raiders.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`, `AIPlaysAll_Macro.cpp`, `AIPlaysAll_Macro.h`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`
- M `SerialPrograms/Source/PanelLists.cpp` (one tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## FRLG Static RNG: Italian Snorlax (11 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_BlindNavigation.cpp`

## The tables of the Safari Zone on Linux (23 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_SafariOptimalAction.cpp`, `PokemonFRLG_SafariOptimalAction.h` (`safari_table_file()`)

## NS2: Wired Pro Controller without developer mode, experimental (12 December 2026)

- M `SerialPrograms/Source/Controllers/SerialPort/SerialPABotBase.cpp`

## The Joy-Cons of the Switch 2 (1 January 2027)

- Pokémon Automation's #2316, #2320, #2328, #2329 and #2332: A `SerialPrograms/Source/NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_Joycon.h`, M `NintendoSwitch_PABotBase2_Joycon.h` there, `SerialPrograms/Source/NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.h`, `SerialPrograms/Source/Controllers/PABotBase2/SerialPABotBase2_Descriptor.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/Controllers/SerialPort/SerialPABotBase.cpp`, `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `SerialPrograms/Source/Controllers/PABotBase2/PABotBase2_DeviceHandle_Tests.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_BoardReady.cpp`

## A virtual controller on this computer, instead of a board (23 December 2026)

- M `Common/Cpp/Sockets/ClientSocket_POSIX.cpp`, `ClientSocket_WinSocket.cpp` (small packets go out at once)
- M `SerialPrograms/Source/Controllers/ControllerTypes.h`, `ControllerTypeStrings.cpp`, `ControllerSelectorWidget.cpp`, `ControllerSession.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`

## Harmless log lines as Info instead of warnings (12 December 2026)

- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistorySession.cpp`, `AudioPipeline/Sources/AudioSource_Device.cpp`, `VideoPipeline/VideoSession.cpp`

## Keeping the computer awake on a Mac and on Linux (24 December 2026)

- M `SerialPrograms/Source/CommonFramework/Environment/SystemSleep.h`, `SystemSleep_Apple.tpp`, `SystemSleep_Linux.tpp`
- A `SerialPrograms/Source/CommonFramework/Environment/SystemSleep_Tests.cpp`, `SystemSleep_Tests.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Waiting for a listener without using the processor (23 December 2026)

- M `Common/Cpp/ListenerSet.h`, `ListenerSet.cpp` (its tests)

## Stream without OBS on Linux: VAAPI and OpenH264 (14 December 2026)

- M `SerialPrograms/CMakeLists.txt` (the headers of `3rdParty/OpenH264-2.6` as a system include folder), A `3rdParty/OpenH264-2.6/` (4 public headers of OpenH264 2.6.0, `README.md`, `LICENSE`)

## Player 2 over the internet (14 December 2026)

- M `SerialPrograms/CMakeLists.txt` (links libdatachannel), A `SerialPrograms/cmake/DataChannel.cmake`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`, `MainWindow.h`

## Messages on a phone, and at any other address (23 December 2026)

- M `SerialPrograms/Source/Integrations/DiscordWebhook.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`

## Old messages deleted from a Discord channel (27 December 2026)

- M `SerialPrograms/Source/Integrations/DiscordWebhook.cpp`, `DiscordWebhookSettings.cpp`, `DiscordWebhookSettings.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`

## Signed updates (15 December 2026)

- M `SerialPrograms/CMakeLists.txt` (Monocypher's two C files with warnings off), M `SerialPrograms/cmake/SourceFiles.cmake`, A `3rdParty/Monocypher-4.0.3/` (`monocypher.c/.h`, `monocypher-ed25519.c/.h` and `LICENCE.md` of Monocypher 4.0.3, unmodified)

## Newer versions of SDL and Monocypher, and no zlib1.dll (28 December 2026)

Not counted in the table above.

- M `3rdPartyBinaries/SDL3.dll`, `SDL3.lib` and eight headers of `3rdParty/SDL3/` (SDL 3.4.22, unmodified, from its release)
- D `3rdPartyBinaries/zlib1.dll` (fetched by `SerialPrograms/cmake/FetchDiscordBinaries.cmake` for a build with D++)
- M `SerialPrograms/CMakeLists.txt`, `.gitignore`

## The stream's picture made with own code (23 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_StreamPixels.cpp`, `AIPlaysAll_StreamPixels.h`, `AIPlaysAll_StreamPixels_x64_AVX2.cpp`, `AIPlaysAll_StreamPixels_x64_AVX2.h`
- M `SerialPrograms/CMakeLists.txt` (the new file is compiled for AVX2), M `SerialPrograms/cmake/SourceFiles.cmake`

## Co-op after Pokémon Automation's gamepad mapping (21 December 2026)

- M `SerialPrograms/Source/ControllerInput/ControllerInput.h`
- M `SerialPrograms/Source/NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.cpp`, `NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchInputState.h`

## No graphics device for a window that does not need one (23 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/UI/VideoDisplayWidget.h`, `VideoDisplayWidget.cpp` (the display is made when it is shown; the mouse is measured on the video, 24 December 2026)
- M `SerialPrograms/Source/CommonFramework/Main.cpp` (no hidden `QQuickWidget` in the main window any more)
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h`, `VideoFrameConversion.cpp` (the colors that matched are kept for the next start)

## Pokémon Automation's Qt-free video frames and fixed video descriptors (21 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/SnapshotManager.cpp`, `SnapshotManager.h` (moved from `Backends/` by #2049; this fork's `VideoFrameConverter` makes the pictures; closing it waits for the tasks themselves), `SnapshotManager_Tests.cpp` (a test of that)
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.cpp`, `VideoFrameConversion.h`, `VideoFrameQt.cpp`, `VideoFrameQt.h`, `CameraWidgetQt6_QQuickWidget.cpp`, `CameraWidgetQt6_QQuickWidget.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceDescriptor.cpp`, `VideoSourceOption.cpp`, `VideoSession.cpp`, `VideoSession.h`, `UI/VideoSourceSelectorWidget.cpp`, `UI/VideoSourceSelectorWidget.h`, `Sources/VideoSource_MgbaLink.cpp`, `Sources/VideoSource_MgbaLink.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemoryTest.cpp`

## Smaller logos in memory (23 December 2026)

- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.cpp` (a logo is kept at 320 pixels at most)
- M `SerialPrograms/Source/PanelLists.cpp` (the box of the games keeps small ones)

## Pokémon Automation's MCP server in the settings (21 December 2026)

- M `SerialPrograms/Source/CommonFramework/Main.cpp` (the server is started by `AIPlaysAll_PaMcpServer` instead of from `--mcp` only)
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `GlobalSettingsPanel.h` (options `MCP_SERVER`, `MCP_PORT`)
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp` (the panel is added to and removed from the tracker as in #2141, where this window builds it; no MCP checkbox)
- M `SerialPrograms/Source/Integrations/McpServer/McpServerTools.cpp` (`get_logs` without keys and the name of the account, 24 December 2026; `get_status` with the story, the badges, the resets and what failed, 28 December 2026)

## The documents follow the window with the cross (2 January 2027)

- M `AGENTS.md`, `CONTRIBUTING.md`, `CodingAgentContext/AutomationProgramPatterns.md`, `SerialPrograms/README.md`, `SerialPrograms/BuildInstructions/` (four guides): links, versions and names that were out of date
- M the documents of this fork: `README.md`, `ROADMAP.md`, `MILESTONES.md`, `docs/` with `docs/roadmap/`, and the README files next to the code; `.github/ISSUE_TEMPLATE/bug_report.yml`, `hardware_report.yml`
- M the texts of the guides that a generator writes: `Mobile/tools/autoplay_guide.py`, `SerialPrograms/Tools/GBStoryGen/Source/Write.cpp`, `SerialPrograms/Tools/LGPEStoryGen/Data/guide.md`, `SerialPrograms/Tools/SinnohStoryGen/Source/Guide.cpp`
- D what nothing used any more: six recordings of the removed Python bot (`Mobile/tests/fixtures/battle_screens.json`, `battle_party_screens.json`, `fight/features*.json`), `SerialPrograms/Source/Pokemon/AutoStory/Pokemon_AutoStoryStats.h`, `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/frlg-running-refused.json`, `pi-agent-new-card.json`

## The program's own texts follow the window with the cross (2 January 2027)

- What is wrong with the picture is said again in the window (the card is open in another installation, colour bars, the console does not take the keyboard), and *Say what you want* finds the AI Assistant: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp` (its tests)
- No button *Show the tour* in the guide to the consoles, as the tour is gone: M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- Texts that named the old window: M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/QoLMacros/PokemonSwSh_FastCodeEntry.cpp`, the `*_AutoStory.cpp` of the Pokémon games, `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.cpp`, and in `SerialPrograms/Source/AIPlaysAll/` the files `AIPlaysAll_CardFeed.cpp`, `AIPlaysAll_DirectStream.cpp`, `AIPlaysAll_Discord.cpp`, `AIPlaysAll_Language.cpp`, `AIPlaysAll_PartCounts.cpp`, `AIPlaysAll_StreamPanel.cpp`, `AIPlaysAll_UpdateDialog.cpp`, `AIPlaysAll_Usage.cpp`, `Assistant/Assistant_Play.cpp`, `GameBoyStory/GameBoyStory_Program.cpp` and four files of `ClaudePlays/`
- The errors and their help say where the controller, the sound and the size of the picture are chosen now (*Everything on one page*): M `SerialPrograms/Source/Controllers/Controller.cpp`, `ControllerSession.cpp`, `SerialPrograms/Source/CommonTools/StartupChecks/AudioInputCheck.cpp`, `StartProgramChecks.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ErrorHelp.cpp`, `AIPlaysAll_WakeOrRestart.cpp`
- M the translations of those texts in `SerialPrograms/Source/AIPlaysAll/Resources/lang/`; A `frlg-gift-reset-party.json` in `ja/` and `zh/`

## An AI agent starts and stops the program (1 January 2027)

- M `SerialPrograms/Source/Integrations/McpServer/McpServerTools.cpp` (`start_program` presses Start in the window first, `get_status` names the picked program)
- M `SerialPrograms/Source/Integrations/ProgramTracker.cpp`, `ProgramTracker.h` (#2235 and #2263 on this fork's tracker; no buttons from outside while AI Plays runs)
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp` (the window for `AIPlaysAll_PaMcpServer`)
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp` (the text of `MCP_SERVER`)

## An own JPEG encoder (23 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_FastJpeg.cpp`, `AIPlaysAll_FastJpeg.h`, `AIPlaysAll_FastJpeg_x64_AVX2.cpp`, `AIPlaysAll_FastJpeg_x64_AVX2.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.cpp` (the JPEG of a frame)
- M `SerialPrograms/CMakeLists.txt` (the new file is compiled for AVX2), M `SerialPrograms/cmake/SourceFiles.cmake`

## Device Aliases per installation (22 December 2026)

- M `SerialPrograms/Source/CommonFramework/Options/DeviceDropdownAliases.cpp`, `DeviceDropdownAliases.h` (the table shows what this installation uses, `AIPlaysAll_OwnDevices`; the other rows are hidden and saved)

## The capture card without Qt's camera (23 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/QCameraWorker.h` (reads the card with `AIPlaysAll_CardReader`; `QCamera` when that gives nothing)
- M `SerialPrograms/cmake/SourceFiles.cmake`

## The capture card of an installation is not connected (24 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `VideoSession.h`, `VideoSourceOption.cpp`, `VideoSourceOption.h`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioOption.cpp`, `AudioOption.h`, `AudioSession.cpp`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleSystemOption.cpp`

## Wake the Switch 2 (22 December 2026)

- A `.github/workflows/switch-wake.yml`
- A `SwitchWake/README.md`
- A `SwitchWake/CMakeLists.txt`
- A `SwitchWake/sdkconfig.defaults`
- A `SwitchWake/main/CMakeLists.txt`
- A `SwitchWake/main/switch_wake.c`
- A `SwitchWake/main/wake_advert.h`
- A `SwitchWake/bin/switch-wake-esp32.bin`
- A `SwitchWake/bin/switch-wake-esp32s3.bin`

## Wake or Restart the Switch, and the setup of the board on a Mac (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_WakeOrRestart.cpp`, `AIPlaysAll_WakeOrRestart.h`
- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Panels.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Messages on the video (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_VideoMessages.cpp`, `AIPlaysAll_VideoMessages.h`, `AIPlaysAll_VideoMessages_Tests.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp` (the setting), `ProgramSession.cpp` (the error that a program stops with)
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoOverlayOption.cpp`, `VideoOverlayOption.h` (`log_turned_off`), `VideoOverlaySession.cpp`, `VideoOverlaySession.h` (rows, the color of a line without one)
- M `SerialPrograms/Source/GameConsole/ConsoleHandle.cpp`, `SerialPrograms/Source/GameConsole/UI/CommandRowWidget.cpp` (the levels in the menu *Overlays*)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Typewriter: Japanese kana and a Japanese keyboard (27 December 2026)

- M `SerialPrograms/Source/ControllerInput/Keyboard/KeyboardHidButtons.h`
- M `SerialPrograms/Source/NintendoSwitch/Programs/Typewriter/NintendoSwitch_Typewriter.cpp`, `NintendoSwitch_Typewriter.h`, `NintendoSwitch_Typewriter_Tests.cpp`, `NintendoSwitch_Typewriter_Tests.h`
- A `SerialPrograms/Source/NintendoSwitch/Programs/Typewriter/NintendoSwitch_TypewriterJapanese.cpp`, `NintendoSwitch_TypewriterJapanese.h`, `NintendoSwitch_TypewriterJapanese_Tests.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Pokémon HOME: what is missing from the living dex (27 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonHome/Programs/PokemonHome_BoxSorterLivingDex.cpp`, `PokemonHome_BoxSorterLivingDex.h`
- M `SerialPrograms/Source/VideoGames/PokemonHome/PokemonHome_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonHome/Programs/PokemonHome_LivingDexReport.cpp`, `PokemonHome_LivingDexReport.h`, `PokemonHome_LivingDexReportFiles.cpp`, `PokemonHome_LivingDexReport_Tests.cpp`, `PokemonHome_LivingDexReport_Tests.h`
- M `SerialPrograms/cmake/SourceFiles.cmake`

## A wireless board for the Switch 2 (26 December 2026)

- A `.github/workflows/switch2-wireless.yml`
- A `Switch2Wireless/README.md`
- A `Switch2Wireless/CMakeLists.txt`
- A `Switch2Wireless/get_espp.sh`
- A `Switch2Wireless/partitions.csv`
- A `Switch2Wireless/sdkconfig.defaults`
- A `Switch2Wireless/main/BoardCore.h`
- A `Switch2Wireless/main/CMakeLists.txt`
- A `Switch2Wireless/main/main.cpp`
- A `Switch2Wireless/bin/switch2-wireless-esp32s3.bin`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_BoardFirmware.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_BoardFirmware.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Switch2Wireless.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Switch2Wireless.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Switch2Wireless_Tests.cpp`
- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Panels.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Your own colors on the wireless Pro Controller 2 (1 January 2027)

- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Switch2Wireless.cpp`, `AIPlaysAll_Switch2Wireless.h`, `AIPlaysAll_Switch2Wireless_Tests.cpp`
- M `Switch2Wireless/main/BoardCore.h`, `main.cpp`, `CMakeLists.txt`, `Switch2Wireless/CMakeLists.txt`, `README.md`, `Switch2Wireless/bin/switch2-wireless-esp32s3.bin`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/switch2-colors.json`, M `switch2-wireless.json` there

## A Raspberry Pi as the controller of a Switch 1 (27 December 2026)

- A `.github/workflows/switch-pi.yml`
- A `SwitchPi/` (`aiplaysall_switch_pi.py`, `install.sh`, `aiplaysall-switch-pi.service`, `requirements.txt`, `README.md`, and the tests)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchPi.cpp`, `AIPlaysAll_SwitchPi.h`, `AIPlaysAll_SwitchPiController.*`, `AIPlaysAll_SwitchPiSelector.*`, `AIPlaysAll_SwitchPiSetup.*`, `AIPlaysAll_SwitchPi_Tests.cpp`
- M `SerialPrograms/Source/Controllers/ControllerTypes.h`, `ControllerTypeStrings.cpp`, `ControllerSelectorWidget.cpp`, `ControllerSession.cpp`
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## The same buttons on several Switches (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SameButtons.cpp`, `AIPlaysAll_SameButtons.h`, `AIPlaysAll_MacroSeveral.cpp`, `AIPlaysAll_MacroSeveral.h`
- M `SerialPrograms/Source/GameConsole/Panels/GameConsole_MultiConsoleViewer.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleSystemSession.cpp`, `ConsoleSystemSession.h` (`on_focus_out()`, `release_held_input()`)
- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Panels.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Trading boxes with a link code in Scarlet/Violet and Legends: Z-A (27 December 2026)

- A `SerialPrograms/Source/NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTradeFlow.*`, `NintendoSwitch_LinkTradeWords.*`, `NintendoSwitch_LinkTradePrograms.*`, `NintendoSwitch_LinkTrade_Tests.*`
- A `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_NumberPadReader.*`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Trading/PokemonSV_LinkTrade.*`, `PokemonSV_BoxTradeWithCode.*`
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Trading/PokemonLZA_LinkTrade.*`, `PokemonLZA_BoxTradeWithCode.*`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Trading/PokemonSV_SelfBoxTrade.*`, `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Trading/PokemonLZA_SelfBoxTrade.*`, `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## One working memory for the AI models (23 December 2026)

- M `SerialPrograms/Source/ML/Models/ML_OrtEnv.cpp`, `ML_ONNXRuntimeHelpers.cpp` (the models use `AIPlaysAll_ModelMemory`)
- M `SerialPrograms/cmake/SourceFiles.cmake`

## A Switch that refuses a wired Pro Controller gets NS1: Wired Controller (27 December 2026)

- M `SerialPrograms/Source/NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.cpp`, `NintendoSwitch_PABotBase2_OemController.h` (`usb_refused()`)
- M `SerialPrograms/Source/NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_WiredController.cpp`, `NintendoSwitch_PABotBase2_WiredController.h` (`console_connected()`)
- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `ControllerSession.h` (`set_controller_of_program()`, `wait_until_connected()`), `ControllerSelectorWidget.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.cpp`, `MultiConsoleProgramSession.cpp` (`AIPlaysAll::use_wired_controller_if_refused()`)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Messages with a sound on this computer (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PcAlert.cpp`, `AIPlaysAll_PcAlert.h` (the card, the tunes, the settings and the unit test)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShortSounds.cpp`, `AIPlaysAll_ShortSounds.h` (28 December 2026: short sounds without Qt's `QSoundEffect`, also for the beeps of `AIPlaysAll_PokemonDS.cpp`)
- M `SerialPrograms/Source/CommonFramework/Notifications/ProgramNotifications.cpp` (`send_raw_notification()`: a message that pings)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Discord.cpp`, `AIPlaysAll_Discord.h` (the end of a program and AIPlaysAll's own messages; `this_installation()` for others)
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `GlobalSettingsPanel.h` (`PC_ALERTS`), `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SettingsSearch.cpp` (its group)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/pc-alert.json`

## The board lets go of the console after Stop (27 December 2026)

- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`, `MainWindow.h` (`let_go_of_consoles()`, when the panel of a stopped program is closed)
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp`, `ProgramSession.h` (`was_stopped()`)
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `GlobalSettingsPanel.h` (`LET_GO_AFTER_STOP`)
- M `SerialPrograms/Source/Controllers/ControllerConnection.h` (`let_go()`), `ControllerSession.cpp`, `ControllerSession.h` (`let_go_of_console()`)
- M `SerialPrograms/Source/Controllers/PABotBase2/PABotBase2_Connection.cpp`, `PABotBase2_Connection.h` (`let_go()`, `take_back()`), `SerialPABotBase2_Connection.cpp` (`AIPlaysAll::take_back_console()`)
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.cpp`, `MultiConsoleProgramSession.cpp` (`AIPlaysAll::reach_console_again()`)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Favorites in the list of programs (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Favorites.cpp`, `AIPlaysAll_Favorites.h` (which programs have a star, with their unit test)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp` (the stars and the section *Favorites* on the page with the programs, and their checks in the setup test), `AIPlaysAll_Home.h` (`HomeProgram::id`)
- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.cpp`, `PanelList.h` (`ProgramSummary::identifier`), `SerialPrograms/Source/PanelLists.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/favorites.json`

## The console does not take the keyboard's controller (22 December 2026)

- M `SerialPrograms/Source/NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.h`, `NintendoSwitch2_PABotBase2_OemController.h` (`last_player_number()`, `controller_type()`)
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp` (gives it to the page with the programs)

## A cell of a table that shows up later is as wide as it needs (24 December 2026)

- M `Common/Qt/Options/EditableTableWidget.cpp`

## A faster conversion of the capture card's frames (23 December 2026)

- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion_x64_AVX2.cpp`, `VideoFrameConversion_x64_AVX2.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.cpp`, `VideoFrameConversion.h`
- M `SerialPrograms/CMakeLists.txt` (the new file is compiled for AVX2), M `SerialPrograms/cmake/SourceFiles.cmake`

## Refused connections on Windows, and a server that stops at once (23 December 2026)

- M `Common/Cpp/Sockets/ClientSocket_WinSocket.cpp`, `ServerSocket_WinSocket.cpp`, `ServerSocket_POSIX.cpp`
- M `Common/Cpp/Sockets/Sockets_Tests.cpp`, `ServerSocket_Tests.cpp`

## The first picture of a video, asked for twice (23 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/SnapshotManager.cpp`, `SnapshotManager_Tests.cpp`

## The tests that still run are named (23 December 2026)

- M `Common/Cpp/TestRunners/ParallelUnitTestRunner.cpp`, `ParallelUnitTestRunner.h`

## Picture tests in the colors of other capture cards (26 December 2026)

- M `Common/Cpp/TestRunners/TestImageDistortionManager.cpp`, `TestImageDistortionManager.h`, `SerialPrograms/Source/Tests/ImageUnitTest.cpp`, `ImageUnitTest.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TestImageColors.cpp`, `AIPlaysAll_TestImageColors.h`
- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.cpp`, `ML_PaddleOCRPipeline.h` (`cut_off_page_arrow()`)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Box/PokemonFRLG_BoxCellOccupiedDetector.cpp`, `PokemonFRLG_BoxCellReader.cpp`, `PokemonFRLG_BoxGenderReader.cpp`, `PokemonFRLG_BoxSelectionModeDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonHome/Inference/PokemonHome_SummaryReader.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (the pin of CommandLineTests, and the flag in the Linux build)

## Readers for the colors of more capture cards (28 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogArrowDetector.cpp` (`DialogArrowMatcher::rmsd_original()`)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TrainerCardDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryImage.cpp`, `PokemonSwSh_AutoStoryImage.h` (`white_limit()`), `PokemonSwSh_AutoStoryScreens.cpp`, `PokemonSwSh_AutoStoryTravel.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DenHunting/PokemonSwSh_DaySkipperTownMap.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Inference/Map/PokemonLZA_TrackedMissionReader.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_UpdateNeededDetector.cpp`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (the pin of CommandLineTests)

## Closing the part that keeps the last video frames (23 December 2026)

- A `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_Tests.cpp`, `StreamHistoryTracker_Tests.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## A clip of a shiny that shows it (25 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ClipRate.cpp`, `AIPlaysAll_ClipRate.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryOption.cpp`, `StreamHistorySession.cpp`, `StreamHistorySession.h`, `StreamHistoryTracker_Null.h`, `StreamHistoryTracker_SaveFrames.cpp`, `StreamHistoryTracker_SaveFrames.h`, `StreamHistoryTracker_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/`: `PokemonFRLG_GiftReset.cpp`, `PokemonFRLG_LegendaryReset.cpp`, `PokemonFRLG_LegendaryRunAway.cpp`, `PokemonFRLG_PrizeCornerReset.cpp`, `PokemonFRLG_ShinyHunt-Fishing.cpp`, `PokemonFRLG_ShinyHunt-Overworld.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.cpp`

## Turning in place without walking away (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TurnInPlace.cpp`, `AIPlaysAll_TurnInPlace.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/`: `PokemonFRLG_Navigation.cpp`, `PokemonFRLG_Navigation.h` (`grass_spin()`), `PokemonFRLG_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/`: `PokemonFRLG_RepelSpots.cpp`, `PokemonFRLG_ShinyHunt-Repel.cpp`, `PokemonFRLG_ShinyHunt-SweetScent.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_StarterRng.cpp`, `PokemonFRLG_StarterRng.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/`: `frlg-turn-in-place.json` in each language
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Messages of the board (24 December 2026)

- A `SerialPrograms/Source/Controllers/PABotBase2/PABotBase2_DeviceHandle_Tests.cpp`, `PABotBase2_DeviceHandle_Tests.h` (in `ComputerPrograms_UnitTestRunner.cpp`)
- M `SerialPrograms/Source/Controllers/PABotBase2/PABotBase2_DeviceHandle.cpp`, `PABotBase2_DeviceHandle.h`
- M `Common/PABotBase2/ReliableConnectionLayer/PABotBase2CC_ReliableStreamConnection.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_Controller.cpp`, `NintendoSwitch_PABotBase2_Controller.h`, `NintendoSwitch_PABotBase2_OemController.cpp`, `NintendoSwitch_PABotBase2_OemController.h`, `NintendoSwitch2_PABotBase2_OemController.cpp`
- M `SerialPrograms/Source/Controllers/SerialPort/SerialPABotBase.cpp`, `ControllerSession.cpp`, `RumbleListener.h`
- M `SerialPrograms/Source/Integrations/PybindSwitchController.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## A capture card in another USB port keeps its picture (24 December 2026)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `VideoSession.h`, `VideoSourceOption.h`, `Backends/MediaServicesQt6.cpp`, `Sources/VideoSource_Camera.h`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleSystemOption.cpp`

## FRLG RNG programs: the calibration in ms, the Teachy TV, and the game options (24 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngHelper.cpp`, `PokemonFRLG_RngHelper.h`, `PokemonFRLG_RngCalibration.cpp`, `PokemonFRLG_RngCalibration.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngDisplays.cpp`, `PokemonFRLG_RngDisplays.h`, `PokemonFRLG_SidHelper.cpp`, `PokemonFRLG_SidHelper.h`, and `.cpp` and `.h` of `PokemonFRLG_StarterRng`, `StaticRng`, `GiftRng`, `WildRng`, `RoamingLegendaryRng` and `EggRng` (the game options on the page)

## Raids with every Herba Mystica, and the backup save of Legends: Z-A (24 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_TeraRollFilter.cpp`, `PokemonSV_TeraRollFilter.h`, `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_GameEntry.cpp`, `PokemonLZA_GameEntry.h`, `NonShinyHunting/PokemonLZA_StatsReset.cpp`, `Farming/PokemonLZA_DonutMaker.cpp`

## A tile for Pokémon XD and one for Pokémon Colosseum (26 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrre.cpp`, `AIPlaysAll_PokemonOrre.h`, `AIPlaysAll_PokemonOrreScreen.cpp`, `AIPlaysAll_PokemonOrreScreen.h`, `AIPlaysAll_PokemonXdEevee.cpp`, `AIPlaysAll_PokemonXdEevee.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/pokemon-xd-colosseum.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ConsoleGuide.cpp`, `AIPlaysAll_Home.cpp`, `AIPlaysAll_SelfTest.cpp`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`
- M `SerialPrograms/Source/PanelLists.cpp` (two tiles)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Pokémon XD and Pokémon Colosseum: chosen Trainer IDs, Shadow Pokémon, Mt. Battle and a shiny hunt (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrreSeedSearch.h`, `AIPlaysAll_PokemonXdRng.cpp`, `AIPlaysAll_PokemonXdRng.h`, `AIPlaysAll_PokemonXdRng_Tests.cpp`, `AIPlaysAll_PokemonXdSeed.cpp`, `AIPlaysAll_PokemonXdSeed.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonColosseumRng.cpp`, `AIPlaysAll_PokemonColosseumRng.h`, `AIPlaysAll_PokemonColosseumSeed.cpp`, `AIPlaysAll_PokemonColosseumSeed.h` (with their tests)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonColosseumHunt.cpp`, `AIPlaysAll_PokemonColosseumHunt.h`, `AIPlaysAll_PokemonOrreMtBattle.cpp`, `AIPlaysAll_PokemonOrreMtBattle.h`, `AIPlaysAll_PokemonOrreMenu.cpp`, `AIPlaysAll_PokemonOrreMenu.h` (with their tests)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrrePlayer.cpp`, `AIPlaysAll_PokemonOrrePlayer.h` (taken out of `AIPlaysAll_PokemonOrre.cpp`)
- A `SerialPrograms/Source/AIPlaysAll/Licenses/yatsuna827-MIT.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `colosseum-rng.json`, `colosseum-shiny-hunt.json`, `mt-battle.json`, `xd-rng.json`, `xd-trainer-id.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrre.cpp`, `AIPlaysAll_PokemonOrre.h`, `AIPlaysAll_PokemonOrreScreen.cpp`, `AIPlaysAll_PokemonOrreScreen.h`, `AIPlaysAll_PokemonXdEevee.cpp`, `AIPlaysAll_PokemonXdEevee.h`, `AIPlaysAll_SelfTest.cpp`, `Resources/lang/*/pokemon-xd-colosseum.json`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Pokémon XD and Pokémon Colosseum: Auto Story (29 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrreAutoStory.cpp`, `AIPlaysAll_PokemonOrreAutoStory.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrreStory.cpp`, `AIPlaysAll_PokemonOrreStory.h`, `AIPlaysAll_PokemonOrreStory_Colosseum.cpp`, `AIPlaysAll_PokemonOrreStory_XD.cpp`, `AIPlaysAll_PokemonOrreStoryTask.cpp`, `AIPlaysAll_PokemonOrreStoryTask.h`, `AIPlaysAll_PokemonOrreStoryRun.cpp`, `AIPlaysAll_PokemonOrreStoryRun.h` (with their tests)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrreWays.cpp`, `AIPlaysAll_PokemonOrreWays.h`, `AIPlaysAll_PokemonOrreWorld.h`, `AIPlaysAll_PokemonOrreDisc.cpp`, `AIPlaysAll_PokemonOrreDisc.h`, `AIPlaysAll_PokemonOrreDisc_Tests.cpp`, `AIPlaysAll_PokemonOrreRoute.cpp`, `AIPlaysAll_PokemonOrreRoute.h`, `AIPlaysAll_PokemonOrreRoute_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/orre-auto-story.json`
- A `docs/ORRE-AUTOSTORY.md`, `docs/COLOSSEUM-AUTOSTORY.md`, `docs/XD-AUTOSTORY.md` (the last two are written by a test of `AIPlaysAll_PokemonOrreStory.cpp`)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonOrre.cpp`, `AIPlaysAll_PokemonOrrePlayer.cpp`, `AIPlaysAll_PokemonOrrePlayer.h`, `AIPlaysAll_PokemonOrreMtBattle.cpp`, `AIPlaysAll_PokemonOrreMtBattle.h`, `AIPlaysAll_PokemonColosseumHunt.cpp`, `AIPlaysAll_PokemonColosseumHunt.h`, `AIPlaysAll_SelfTest.cpp`, `ClaudePlays/ClaudePlays_Program.cpp`, `ClaudePlays/ClaudePlays_Program.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Scarlet and Violet: Synchro Machine Farmer (26 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Farming/PokemonSV_SynchroMachineFarmer.cpp`, `PokemonSV_SynchroMachineFarmer.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Overworld/PokemonSV_SynchroMachineDetector.cpp`, `PokemonSV_SynchroMachineDetector.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`, `PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/synchro-machine-farmer.json`; M `lang/de.json`, `es.json`, `fr.json` (the names of BP and the Terarium in the game)

## Scarlet and Violet: the programs that players asked for (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxInfoReader.cpp`, `PokemonSV_BoxInfoReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Map/PokemonSV_OutbreakReader.cpp`, `PokemonSV_OutbreakReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_TeraRewardTable.cpp`, `PokemonSV_TeraRewardTable.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Boxes/PokemonSV_BoxSortPlan.cpp`, `PokemonSV_BoxSortPlan.h`, `PokemonSV_BoxSorter.cpp`, `PokemonSV_BoxSorter.h`, `PokemonSV_CandyRoutines.cpp`, `PokemonSV_CandyRoutines.h`, `PokemonSV_MassEvolve.cpp`, `PokemonSV_MassEvolve.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Farming/PokemonSV_BlueberryQuestPlan.cpp`, `PokemonSV_BlueberryQuestPlan.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/FormHunting/PokemonSV_RememberMove.cpp`, `PokemonSV_RememberMove.h`; M `PokemonSV_ThreeSegmentDudunsparceFinder.cpp`, `PokemonSV_ThreeSegmentDudunsparceFinder.h` (written anew)
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/General/PokemonSV_MarkWalker.cpp`, `PokemonSV_MarkWalker.h`, `PokemonSV_StatsResetStarter.cpp`, `PokemonSV_StatsResetStarter.h`; M `PokemonSV_SizeChecker.cpp`, `PokemonSV_SizeChecker.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/ShinyHunting/PokemonSV_OutbreakFinder.cpp`, `PokemonSV_OutbreakFinder.h`, `PokemonSV_ShinyHunt-MassOutbreak.cpp`, `PokemonSV_ShinyHunt-MassOutbreak.h`; M `PokemonSV_AreaZeroPlatform.cpp`, `PokemonSV_AreaZeroPlatform.h`, `PokemonSV_ShinyHunt-AreaZeroPlatform.cpp`, `PokemonSV_ShinyHunt-AreaZeroPlatform.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/TeraRaids/PokemonSV_AutoHostMultiGame.cpp`, `PokemonSV_AutoHostMultiGame.h`, `PokemonSV_TeraHostRoll.cpp`, `PokemonSV_TeraHostRoll.h`; M `PokemonSV_TeraMultiFarmer.cpp`, `PokemonSV_TeraMultiFarmer.h`, `PokemonSV_TeraRoutines.cpp`, `PokemonSV_TeraRoutines.h`, `PokemonSV_TeraSelfFarmer.cpp`, `PokemonSV_TeraSelfFarmer.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Tera/PokemonSV_TeraRewardsReader.cpp`, `PokemonSV_TeraRewardsReader.h`; `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_EggPowerSandwichOption.cpp`, `PokemonSV_EggPowerSandwichOption.h`, `PokemonSV_TeraRollFilter.cpp`, `PokemonSV_TeraRollFilter.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.cpp`, `PokemonSV_Battles.h`; `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Eggs/PokemonSV_EggAutonomous.cpp`, `PokemonSV_EggAutonomous.h`, `PokemonSV_EggFetcher.cpp`; `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Farming/PokemonSV_BBQSoloFarmer.cpp`, `PokemonSV_BBQSoloFarmer.h`, `PokemonSV_BlueberryQuests.cpp`, `PokemonSV_BlueberryQuests.h`; `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Glitches/PokemonSV_WildItemFarmer.cpp`; `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.cpp`, `PokemonSV_GameEntry.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`, `PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/CommonTools/Options/StringSelectTableOption.h`; `SerialPrograms/Source/Pokemon/Options/Pokemon_BoxSortingTable.cpp`, `Pokemon_BoxSortingTable.h`; `SerialPrograms/Source/Pokemon/Pokemon_CollectedPokemonInfo.cpp`, `Pokemon_CollectedPokemonInfo.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/sv-*.json` (`area-zero-faint`, `attack-check`, `auto-host-multi`, `bbq-order`, `box-sorter`, `egg-options`, `mark-walker`, `mass-evolve`, `multi-farmer-roll`, `outbreaks`, `raid-filter`, `size-checker-stop`, `starter-reset`)

## A Trainer ID that is not sure gives no SIDs (24 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_DigitReader.cpp`, `PokemonFRLG_DigitReader.h`, `PokemonFRLG_TrainerIdReader.cpp`, `PokemonFRLG_TrainerIdReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidHelper.cpp`, `PokemonFRLG_RngDisplays.cpp`, `PokemonFRLG_RngDisplays.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/TestPrograms/PokemonFRLG_ReadTrainerId.cpp`

## FRLG Egg RNG checks its target first (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_ShinyEggPlan.cpp`, `PokemonFRLG_ShinyEggPlan.h`, `PokemonFRLG_ShinyEggPlan_Tests.cpp`, `PokemonFRLG_ShinyEggPlan_Tests.h` (which pickup makes the egg that waits shiny)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_EggRng.h`, `PokemonFRLG_RngTargetSearch.cpp`, `PokemonFRLG_RngTargetSearch.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/frlg-shiny-egg.json`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_EggRngChecks.cpp`, `PokemonFRLG_EggRngChecks.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_EggRng.cpp`, `PokemonFRLG_RngLoopRoutines.cpp`, `PokemonFRLG_RngLoopRoutines.h`, `PokemonFRLG_RngLoop_Tests.cpp`
- M `SerialPrograms/Source/Pokemon/Pokemon_AdvRng.h`, `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggBreeder.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## SID Finder: the Secret ID of a save from one shiny (25 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidFinder.cpp`, `PokemonFRLG_SidFinder.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_WildPid.cpp`, `PokemonFRLG_WildPid.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidSearch.cpp`, `PokemonFRLG_SidSearch.h`, `PokemonFRLG_SidSearch_Tests.cpp`, `PokemonFRLG_SidSearch_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_SummaryNumberReader.cpp`, `PokemonFRLG_SummaryNumberReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Panels.cpp`, `PokemonFRLG_Tests.cpp`, `Inference/PokemonFRLG_StatsReader.cpp` (only a test: the level on the blue summary of a shiny)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidHelper.cpp`, `PokemonFRLG_SidHelper.h` (28 December 2026: the Trainer Card in a game that has a Pokédex)
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Ruby, Sapphire and Emerald: RNG, IDs, eggs, the lottery and the Berry Blender (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_CatchRng.cpp`, `PokemonRSE_CatchRng.h`, `PokemonRSE_EggCore.cpp`, `PokemonRSE_EggCore.h`, `PokemonRSE_EggPlanner.cpp`, `PokemonRSE_EggPlanner.h`, `PokemonRSE_EggRng.cpp`, `PokemonRSE_EggRng.h`, `PokemonRSE_EggTiming.cpp`, `PokemonRSE_EggTiming.h`, `PokemonRSE_Lottery.cpp`, `PokemonRSE_Lottery.h`, `PokemonRSE_LotteryCore.cpp`, `PokemonRSE_LotteryCore.h`, `PokemonRSE_Lottery_Tests.cpp`, `PokemonRSE_Lottery_Tests.h`, `PokemonRSE_RngCore.cpp`, `PokemonRSE_RngCore.h`, `PokemonRSE_RngData.h` (generated), `PokemonRSE_RngOptions.cpp`, `PokemonRSE_RngOptions.h`, `PokemonRSE_RngSession.cpp`, `PokemonRSE_RngSession.h`, `PokemonRSE_RngStatics.cpp`, `PokemonRSE_RngStatics.h`, `PokemonRSE_RngTiming.cpp`, `PokemonRSE_RngTiming.h`, `PokemonRSE_Rng_Tests.cpp`, `PokemonRSE_Rng_Tests.h`, `PokemonRSE_SidFinder.cpp`, `PokemonRSE_SidFinder.h`, `PokemonRSE_StarterRng.cpp`, `PokemonRSE_StarterRng.h`, `PokemonRSE_StaticRng.cpp`, `PokemonRSE_StaticRng.h`, `PokemonRSE_TrainerIdFinder.cpp`, `PokemonRSE_TrainerIdFinder.h`, `PokemonRSE_TrainerIds.cpp`, `PokemonRSE_TrainerIds.h`, `PokemonRSE_WildRng.cpp`, `PokemonRSE_WildRng.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_BerryBlender.cpp`, `PokemonRSE_BerryBlender.h`, `PokemonRSE_BerryBlender_Tests.cpp`, `PokemonRSE_BerryBlender_Tests.h`, `PokemonRSE_BlenderBerryTable.cpp`, `PokemonRSE_BlenderBerryTable.h`, `PokemonRSE_BlenderTiming.cpp`, `PokemonRSE_BlenderTiming.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_BlenderDetector.cpp`, `PokemonRSE_BlenderDetector.h`, `PokemonRSE_DigitReader.cpp`, `PokemonRSE_DigitReader.h`, `PokemonRSE_NewGameScreens.cpp`, `PokemonRSE_NewGameScreens.h`, `PokemonRSE_StatsReader.cpp`, `PokemonRSE_StatsReader.h`, `Menus/PokemonRSE_BerryPocketReader.cpp`, `Menus/PokemonRSE_BerryPocketReader.h`
- A `SerialPrograms/Tools/RSERngData/gen_encounters.py` (makes the tables of the wild Pokémon)
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Panels.cpp`, `PokemonRSE_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_WildItem.cpp`, `PokemonFRLG_WildItem.h` (the held item of a wild Pokémon in FireRed and LeafGreen)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_WildRng.cpp`, `PokemonFRLG_WildRng.h`, and AIPlaysAll's own `PokemonFRLG_RngLoop_Tests.cpp`, `PokemonFRLG_SidSearch.cpp`, `PokemonFRLG_SidSearch.h`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `frlg-held-item.json`, `rse-berry-blender.json`, `rse-eggs.json`, `rse-lottery.json`, `rse-rng.json`, `rse-sid-finder.json`, `rse-trainer-id.json`

## The picture of a separate mGBA on Windows, clearer help in the RNG programs, no Trainer IDs in reports (27 December 2026)

- M `mGBA/bridge.lua`, `bridge_test.lua`, `PROTOCOL.md`, `README.md`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.cpp`, `VideoSource_MgbaLink.h`, `SerialPrograms/Source/Controllers/MgbaLink/MgbaLink_Connection.cpp`, `MgbaLink_Connection.h`, `MgbaLink_Tests.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Programs/RngManipulation/PokemonBDSP_StateRecovery.cpp`, `SerialPrograms/Source/PokemonBDSP/Rng/PokemonBDSP_BlinkRecovery.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RoamingLegendaryRng.cpp`, `PokemonFRLG_RoamingLegendaryRng.h`, `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxNamer.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonHome/Inference/PokemonHome_SummaryReader.cpp`, `SerialPrograms/Source/VideoGames/PokemonSV/Programs/ItemPrinter/PokemonSV_ItemPrinterRNG.cpp`, `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_SeedFinder.cpp`

## SID Finder for Brilliant Diamond and Shining Pearl (26 December 2026)

- A `SerialPrograms/Source/PokemonBDSP/Programs/RngManipulation/PokemonBDSP_SidFinder.cpp`, `PokemonBDSP_SidFinder.h`
- A `SerialPrograms/Source/PokemonBDSP/Rng/PokemonBDSP_SidSearch.cpp`, `PokemonBDSP_SidSearch.h`, `PokemonBDSP_SidSearch_Tests.cpp`, `PokemonBDSP_SidSearch_Tests.h`
- M `SerialPrograms/Source/PokemonBDSP/Programs/RngManipulation/PokemonBDSP_IntroSeedFinder.cpp`
- M `SerialPrograms/Source/PokemonBDSP/PokemonBDSP_Panels.cpp`, `PokemonBDSP_Tests.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/Pokecon-BDSPRNG-MIT.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/bdsp-sid-finder.json`

## Programs that players asked for in Brilliant Diamond and Shining Pearl (27 December 2026)

Taken from Pokémon Automation (#2150, #2152, #2153) and theAstroGoth's branch `blinks`; the names below start with `SerialPrograms/Source/PokemonBDSP/`:

- A the programs `PokemonBDSP_StarterRng.*`, `StaticRng.*`, `WildRng.*`, `FishingRng.*`, `EggRng.*` and `FossilRng.*` in `Programs/RngManipulation/`, with their navigation, `PokemonBDSP_StaticEncounters.*` and `PokemonBDSP_EggParentOption.*`
- A `Rng/PokemonBDSP_BlinkHold.*`, `DexTrips.*`, `PokemonBlinkRecovery.*`, `PokemonStateReidentifier.*`, `RngAttempt.*`, `RngCalibration.*`, `RngDatabases.*`, `RngTargets.*`, `TargetAdvancer.*`, `Options/PokemonBDSP_RngFilter.*`, `PokemonBDSP_RngOptions.*`, `PokemonBDSP_Navigation.*`, `PokemonBDSP_SummaryNavigation.*`
- M the other files in `Rng/` and `Inference/Rng/`, `Inference/PokemonBDSP_SummaryReader.*`, `Options/PokemonBDSP_ShortcutDirection.*`, `Programs/PokemonBDSP_GameNavigation.cpp`, `PokemonBDSP_BasicCatcher.h`, `Programs/Eggs/PokemonBDSP_EggRoutines.*`, `PokemonBDSP_EggFeedback.*`, `Programs/RngManipulation/PokemonBDSP_StateRecovery.*`
- M `SerialPrograms/Source/CommonFramework/Options/BoxOption.cpp`, `BoxOption.h`, `SerialPrograms/Source/Pokemon/Pokemon_BdspRng.cpp`, `Pokemon_BdspRng.h`, `Pokemon_BdspEggRng.cpp`

AIPlaysAll's own:

- A `Programs/RngManipulation/PokemonBDSP_StaticSpots.*`, `PokemonBDSP_StaticSpots_Tests.*`, `PokemonBDSP_StaticSpotNavigation.*`, `PokemonBDSP_StaticSpotOption.*`, `PokemonBDSP_TrainerIdRng.*`, `PokemonBDSP_MunchlaxWatch.*`, `Rng/PokemonBDSP_TrainerIdSearch.*`, `PokemonBDSP_TrainerIdSearch_Tests.*`
- A `Programs/ShinyHunting/PokemonBDSP_PokeRadarChain.*`, `PokemonBDSP_RadarPlan.*`, `PokemonBDSP_RadarPlan_Tests.*`, `PokemonBDSP_FossilReset.*`, `PokemonBDSP_RoamerHunt.*`
- A `Programs/Underground/`, `Inference/Underground/`, `Inference/Battles/PokemonBDSP_BattleHudReader.*`, `PokemonBDSP_MoveListReader.*`, `PokemonBDSP_WildNameReader.*`, `Inference/PokemonBDSP_RadarPatches.*`, `PokemonBDSP_RadarPatches_Tests.*`, `PokemonBDSP_TileGrid.*`
- A `Programs/Farming/PokemonBDSP_BattleTower.*`, `PokemonBDSP_BattleTowerLogic.*`, `PokemonBDSP_BattleTower_Tests.*`, `PokemonBDSP_DailyLottery.*`, `Programs/PokemonBDSP_SmallPrograms_Tests.*`
- M `PokemonBDSP_Panels.cpp`, `PokemonBDSP_Tests.cpp`, `Programs/Eggs/PokemonBDSP_EggAutonomous.*`, `PokemonBDSP_EggAutonomousState.*`, `Programs/RngManipulation/PokemonBDSP_IntroSeedFinder.cpp`, `PokemonBDSP_StaticEncounters.h`, `PokemonBDSP_StaticRng.*`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/bdsp-*.json` (ten for each language)

## Clips of a shiny in the games on the Switch (28 December 2026)

- M `SerialPrograms/Source/Pokemon/Pokemon_Notification.cpp`
- M `SerialPrograms/Source/PokemonBDSP/Inference/ShinyDetection/PokemonBDSP_ShinyEncounterDetector.cpp`, `SerialPrograms/Source/VideoGames/PokemonSwSh/Inference/ShinyDetection/PokemonSwSh_ShinyEncounterDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLA/Inference/Sounds/PokemonLA_ShinySoundDetector.cpp`, `PokemonLA_ShinySoundDetector.h`; `SerialPrograms/Source/VideoGames/PokemonLA/Options/PokemonLA_ShinyDetectedAction.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Options/PokemonLZA_ShinyDetectedAction.cpp`, `PokemonLZA_ShinyDetectedAction.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldSensors.h`, `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.cpp`

## A program that listens for a shiny stops when no sound comes in (24 December 2026)

- A `SerialPrograms/Source/CommonTools/StartupChecks/AudioInputCheck.cpp`, `AudioInputCheck.h` (with their test)
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`
- M `SerialPrograms/Source/CommonTools/Audio/AudioPerSpectrumDetectorBase.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Options/PokemonLZA_ShinyDetectedAction.cpp`, `PokemonLZA_ShinyDetectedAction.h`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_TurboMacro.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Farming/PokemonLZA_InPlaceCatcher.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/ShinyHunting/PokemonLZA_SewerHunter.cpp`, `PokemonLZA_BeldumHunter.cpp`, `PokemonLZA_ShinyHunt_HyperspaceLegendary.cpp`, `PokemonLZA_ShinyHunt_OverworldReset.cpp`, `PokemonLZA_ShinyHunt_BenchSit.cpp`, `PokemonLZA_ShinyHunt_FlySpotReset.cpp`, `PokemonLZA_ShinyHunt_HyperspaceHunter.cpp`, `PokemonLZA_ShuttleRun.cpp`, `PokemonLZA_WildZoneCafe.cpp`, `PokemonLZA_WildZoneEntrance.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Choosing mGBA Link as the controller no longer freezes the window (24 December 2026)

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `ControllerSelectorWidget.cpp`, `ControllerSession_Tests.cpp`

## The user to start a game with (24 December 2026)

- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Settings.cpp`, `NintendoSwitch_Settings.h`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_GameEntry.cpp`, `NintendoSwitch_GameEntry.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_HardReset.cpp`; the text of the option in `PokemonFRLG_EggRng.cpp`, `PokemonFRLG_GiftRng.cpp`, `PokemonFRLG_RngHelper.cpp`, `PokemonFRLG_RoamingLegendaryRng.cpp`, `PokemonFRLG_StarterRng.cpp`, `PokemonFRLG_StaticRng.cpp`, `PokemonFRLG_WildRng.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.cpp`, `PokemonSwSh_GameEntry.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/user-profile-position.json`

## Mega Man Battle Network 5 and Mega Man Star Force (25 December 2026)

- M `SerialPrograms/Source/PanelLists.cpp` (two tiles)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## A picture that is black all over, and a folder in OneDrive (24 December 2026)

- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`, `StartProgramChecks.h`
- M `SerialPrograms/Source/CommonTools/VisualDetectors/BlackBorderDetector.cpp`, `BlackBorderDetector.h` (`is_black_all_over()`, with its tests)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Checkup.cpp`, `AIPlaysAll_Checkup.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/onedrive-folder.json`

## Inazuma Eleven: Victory Road (25 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_InazumaEleven.cpp`, `AIPlaysAll_InazumaEleven.h` (with their test), `Licenses/ievr-automatch-MIT.txt`, `Resources/lang/*/inazuma-eleven.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`, `AIPlaysAll_Home.cpp`
- M `SerialPrograms/Source/PanelLists.cpp` (a tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Shiny hunts in Pokémon Gold, Silver and Crystal (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Gen2Memory.cpp`, `AIPlaysAll_Gen2Memory.h` (what the games keep in memory, with its test)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Gen2Shiny.cpp`, `AIPlaysAll_Gen2Shiny.h` (the hunt, its three programs and their tests)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/gen2-shiny.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_MgbaBuiltIn.h`, `AIPlaysAll_MgbaCore.cpp`, `AIPlaysAll_MgbaCore.h` (a program can run the game itself, faster than the console)
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Program.cpp` (the programs in the tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Villager Hunter and Mew Stamps (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_VillagerHunter.cpp`, `AIPlaysAll_VillagerHunter.h`, `AIPlaysAll_VillagerNames.cpp`, `AIPlaysAll_VillagerNames.h` (with their tests), `Licenses/animal-crossing-MIT.txt`, `Resources/lang/*/villager-hunter.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AnimalCrossing.cpp`, `AIPlaysAll_AnimalCrossing.h` (the program in the list)
- A `SerialPrograms/Source/VideoGames/PokemonPokopia/Programs/PokemonPokopia_MewStamps.cpp`, `PokemonPokopia_MewStamps.h` (with their test), `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/pokopia-mew-stamps.json`
- M `SerialPrograms/Source/VideoGames/PokemonPokopia/PokemonPokopia_Panels.cpp` (the program in the list)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Dragon Parts, New Pokémon Snap and Paper Mario (27 December 2026)

- A `SerialPrograms/Source/VideoGames/ZeldaTotK/Programs/ZeldaTotK_DragonParts.cpp`, `ZeldaTotK_DragonParts.h` (with their test)
- M `SerialPrograms/Source/VideoGames/ZeldaTotK/ZeldaTotK_Panels.cpp` (the section Farming)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonSnap.cpp`, `AIPlaysAll_PokemonSnap.h`, `AIPlaysAll_PaperMario.cpp`, `AIPlaysAll_PaperMario.h`, `AIPlaysAll_StillPicture.cpp`, `AIPlaysAll_StillPicture.h` (with their tests)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/totk-dragon-parts.json`, `pokemon-snap.json`, `paper-mario.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`, `AIPlaysAll_Home.cpp`, `AIPlaysAll_SelfTest.cpp` (a tile for Monster Hunter Stories 2 too)
- M `SerialPrograms/Source/PanelLists.cpp` (three tiles)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Gifts and eggs on the 3DS (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DSPokemon.cpp`, `AIPlaysAll_3DSPokemon.h`, `AIPlaysAll_3DSPokemonAdapter.h`, `AIPlaysAll_3DSPokemonEyes.cpp`, `AIPlaysAll_3DSPokemonEyes.h`, `AIPlaysAll_3DSPokemonHunt.cpp`, `AIPlaysAll_3DSPokemonHunt.h`, `AIPlaysAll_3DSPokemonTest.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/3ds-pokemon.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp` (the program in the tile of Ultra Sun and Ultra Moon), `AIPlaysAll_Home.cpp`, `AIPlaysAll_SelfTest.cpp`, M `SerialPrograms/Source/PanelLists.cpp` (the tile of X and Y)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Let's Go: Auto Story (29 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/AutoStory/` (all of it)
- A `SerialPrograms/Tools/LGPEStoryGen/` (all of it), `.github/workflows/lgpe-storygen.yml`, `docs/LGPE-AUTOSTORY.md`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/lgpe-autostory.json`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/PokemonLGPE_Panels.cpp` (the program in the list)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## Let's Go: Hidden Item RNG (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/RNG/PokemonLGPE_HiddenItemRNG.cpp`, `PokemonLGPE_HiddenItemRNG.h`, `PokemonLGPE_HiddenItemRNG_Program.cpp`, `PokemonLGPE_HiddenItemRNG_Program.h`, `PokemonLGPE_HiddenItemRNG_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/lgpe-hidden-item-rng.json`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/PokemonLGPE_Panels.cpp` (the program in the list)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## A serial port that does not open says why (24 December 2026)

- M `Common/Cpp/SerialConnection/SerialConnection.cpp`, `SerialConnection.h`, `SerialConnectionPOSIX.h`, `SerialConnectionWinAPI.h`
- M `SerialPrograms/Source/Controllers/ControllerConnection.h` (`port_refused()`), `ControllerSession.cpp`, `ControllerSession_Tests.cpp`
- M `SerialPrograms/Source/Controllers/PABotBase2/SerialPABotBase2_Connection.cpp`

## The advice of the error card for no sound, a black picture and a port in use (25 December 2026)

- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp` (`error_advice()`, checked by the setup test)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/error-card-sound-port.json`

## Without sound, the audio is not reset every 5 seconds (24 December 2026)

- M `Common/Cpp/Concurrency/Watchdog.h`, `PeriodicRunner_Tests.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioSession.cpp`, `AudioSession.h`, `UI/AudioSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `UI/VideoSourceSelectorWidget.cpp`, `UI/VideoSourceSelectorWidget.h`
- M `SerialPrograms/Source/GameConsole/UI/ConsoleSystemWidget.cpp`
- M `SerialPrograms/Source/CommonTools/StartupChecks/AudioInputCheck.cpp`, `AudioInputCheck.h`

## Scarlet/Violet Egg Autonomous saves before it stops (24 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Eggs/PokemonSV_EggAutonomous.cpp`

## AI Plays: Game Boy games, challenge rules, reading aloud, Suika Game, Balatro and Nintendo DS (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_Balatro.cpp`, `ClaudePlays_BalatroCards.cpp`, `ClaudePlays_BalatroScore.*`, `ClaudePlays_BattleBrain.*`, `ClaudePlays_BattleBrainData.cpp`, `ClaudePlays_Challenge.*`, `ClaudePlays_DualScreen.*`, `ClaudePlays_DualScreenButtons.cpp`, `ClaudePlays_EasyStart.*`, `ClaudePlays_EasyStartWidget.*`, `ClaudePlays_Emulator.*`, `ClaudePlays_Expert.*`, `ClaudePlays_Orders.*`, `ClaudePlays_OrdersWidget.*`, `ClaudePlays_ScreenExperts.h`, `ClaudePlays_Suika.*`, `ClaudePlays_SuikaSees.cpp`, `ClaudePlays_TilePath.*`, and the tests `ClaudePlays_*_Tests.cpp` of these and of the Engine
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/GameBoy/`: `ClaudePlays_ExactPad.*`, `ClaudePlays_GoldSilverCrystal*`, `ClaudePlays_LinksAwakening*`, `ClaudePlays_MarioLand*`, `ClaudePlays_Metroid2*`, `ClaudePlays_RedBlueYellow*`, `ClaudePlays_TradingCardGame*`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Speaker.*`, `AIPlaysAll_WindowTouch.*`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeBattle.*`, `PokemonFRLG_ClaudeChallenge.*`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `ai-plays-aloud.json`, `ai-plays-emulator.json`, `challenge-rules.json`, `game-boy-start.json`, `nintendo-ds.json`, `suika-balatro.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_AnyGame.*`, `ClaudePlays_Consoles.cpp`, `ClaudePlays_Engine.*`, `ClaudePlays_GameCard.*`, `ClaudePlays_Games.*`, `ClaudePlays_KnownGames.cpp`, `ClaudePlays_Program.*`
- M `SerialPrograms/Source/AIPlaysAll/`: `AIPlaysAll_3DS.*`, `AIPlaysAll_Android.cpp`, `AIPlaysAll_Home.cpp`, `AIPlaysAll_Language.cpp`, `AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_MgbaCore.*`, `AIPlaysAll_SelfTest.cpp`, `AIPlaysAll_Setup.*`, `AIPlaysAll_Vita.cpp`, `AIPlaysAll_WiiU.cpp`, `AIPlaysAll_WindowVideo.*`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.*`, `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Tests.cpp`
- M `SerialPrograms/Source/Controllers/MgbaLink/`: `MgbaLink_Connection.*`, `MgbaLink_KeySender.*`, `MgbaLink_KeySender_Tests.cpp`, `MgbaLink_Pacer.*`, `MgbaLink_Protocol.*`, `MgbaLink_Tests.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.*`, `SerialPrograms/Source/PanelLists.cpp`, `SerialPrograms/Source/StaticRegistrationQt.cpp`, `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `mGBA/bridge.lua` (bridge-0.4), `mGBA/bridge_test.lua`, `mGBA/PROTOCOL.md`, `mGBA/README.md`

## AI Plays of Scarlet and Violet: what the AI knows, its tools and its rules (28 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_GameRules.*`, `ClaudePlays_ScarletViolet.*`, `ClaudePlays_ScarletViolet_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/sv-ai-plays.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_AnyGame.*`, `ClaudePlays_Expert.*`, `ClaudePlays_Program.*`, `ClaudePlays_ScreenExperts.h`, `ClaudePlays_Sees.*`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## AI Plays of the other Pokémon games: what the AI knows, its tools and its rules (28 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_SwordShield.*`, `ClaudePlays_BrilliantDiamond.*`, `ClaudePlays_LegendsArceus.*`, `ClaudePlays_LegendsZA.*`, `ClaudePlays_RubySapphireEmerald.*`, each with its `_Tests.cpp`; `ClaudePlays_LetsGo.*`, `ClaudePlays_RoutineHelp.*`, `ClaudePlays_ToolTests.*`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/ai-plays-pokemon-games.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/`: `ClaudePlays_Expert.*`, `ClaudePlays_GameRules.*`, `ClaudePlays_Program.cpp`, `ClaudePlays_ScarletViolet.*`, `ClaudePlays_ScarletViolet_Tests.cpp`, `ClaudePlays_ScreenExperts.h`, `ClaudePlays_Sees.*`, `ClaudePlays_Sees_Tests.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`

## AI Comparison: which AI plays best (26 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Trials.cpp`, `ClaudePlays_Trials.h`, `ClaudePlays_TrialsTable.cpp`, `ClaudePlays_TrialsTable.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_AiComparison.cpp`, `PokemonFRLG_AiComparison.h`, `PokemonFRLG_AiTrials.cpp`, `PokemonFRLG_AiTrials.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_MgbaBuiltIn.h`, `AIPlaysAll_MgbaCore.cpp`, `AIPlaysAll_MgbaCore.h` (the game that is open is set aside and brought back)
- M `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Agent.*`, `Assistant_AiService.h`, `Assistant_Claude.*`, `Assistant_Models.h`, `Assistant_Play.*`, `Assistant_Service.*` (a session with another AI than the chosen one, and what it is called and costs)
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Engine.cpp`, `ClaudePlays_Engine.h` (the game can end a session when the goal is reached, and why it ended)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.cpp`, `PokemonFRLG_Panels.cpp`, `PokemonFRLG_Tests.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.cpp`, `VideoSource_MgbaLink.h` (no crash when another Video Input is picked while a program reads the memory of mGBA)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/ai-comparison.json`

## Scarlet/Violet: no slot without the menu of moves (28 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.cpp`, `PokemonSV_TeraBattleMenus.cpp`

## Scarlet/Violet Stats Reset checks the Attack with Strength Sap (26 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Battles/PokemonSV_OwnHpReader.cpp`, `PokemonSV_OwnHpReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/General/PokemonSV_AttackCheck.cpp`, `PokemonSV_AttackCheck.h`, `PokemonSV_StrengthSap.cpp`, `PokemonSV_StrengthSap.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/General/PokemonSV_StatsReset.cpp`, `PokemonSV_StatsReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## The Auto Story of Scarlet and Violet begins at a new game (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryNewGame.cpp`, `PokemonSV_AutoStoryNewGame.h` (with their test)
- A `SerialPrograms/Source/VideoGames/PokemonSV/Inference/PokemonSV_NewGameScreens.cpp`, `PokemonSV_NewGameScreens.h` (with their test)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/sv-new-game.json`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h`, `PokemonSV_AutoStoryTools.h`, `PokemonSV_AutoStory_Segment_00.cpp`, `PokemonSV_AutoStory_Segment_00.h`, `PokemonSV_AutoStory_Segment_01.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryNewGame.cpp`, `PokemonLZA_AutoStoryNewGame.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## An update of the game that waits, buttons that do nothing yet, and going on from the last save (27 December 2026)

- A `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_UpdateNeededDetector.cpp`, `NintendoSwitch_UpdateNeededDetector.h` (with their tests)
- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_CheckOnlineDetector.cpp`, `NintendoSwitch_UpdatePopupDetector.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_GameEntry.cpp`, `NintendoSwitch_GameEntry.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_HardReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h`, `PokemonSV_AutoStoryNewGame.cpp`, `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h`, `PokemonSV_AutoStory_Segment_00.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-last-save.json`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## The Options of Scarlet/Violet before version 2.0.1, and dark scenes at the start of a program (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_MenuOptionPath.cpp`, `PokemonSV_MenuOptionPath.h` (with their test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_MenuOption.cpp`, `PokemonSV_MenuOption.h`, `PokemonSV_AutoStoryTools.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`
- M `SerialPrograms/Source/CommonTools/VisualDetectors/BlackBorderDetector.cpp`, `BlackBorderDetector.h` (`is_screen_size_border()`, with its tests)

## The Auto Story of Scarlet and Violet opens a closed game (27 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_OpenClosedGame.cpp`, `PokemonSV_OpenClosedGame.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory_Segment_00.cpp`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-last-save.json`, `SerialPrograms/cmake/SourceFiles.cmake`

## The Auto Story of Scarlet and Violet starts with the game open on a menu (29 December 2026)

- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_FailedToConnectDetector.cpp` (with a test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_OpenClosedGame.cpp`

## Start of the Auto Story of Scarlet and Violet loads its last save first (28 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AutoRestart.cpp`, `AIPlaysAll_AutoRestart.h`, `AIPlaysAll_Setup.cpp` (`started_by_itself()` is no longer needed)
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-last-save.json`

## The Auto Story of Scarlet and Violet tells where it is, and stops at the same error (28 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryRun.cpp`, `PokemonSV_AutoStoryRun.h` (with their test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h`, `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h`, `PokemonSV_AutoStory_Segment_00.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_OpenClosedGame.cpp`, `PokemonSV_OpenClosedGame.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AutoRestart.cpp`, `AIPlaysAll_AutoRestart.h` (`started_by_itself()`), `AIPlaysAll_Setup.cpp`, `AIPlaysAll_DirectStreamScene.cpp` (two rows of badges)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-auto-story-services.json`

## Seven faults in the main story of the Auto Story of Scarlet and Violet (28 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryNewGame.cpp`, `PokemonSV_AutoStoryRun.cpp`, `PokemonSV_AutoStoryRun.h` (with a test), `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_03.cpp`, and those of segments 08, 09, 10, 12, 22, 29, 31, 32, 33, 38, 39 and 40
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`, `PokemonSV_WorldNavigation.h`

## No memory dump for an ordinary error (29 December 2026)

- M `SerialPrograms/Source/CommonFramework/ErrorReports/ErrorReports.cpp`, `ErrorReports.h`

## The clock check before the main story of Scarlet and Violet (28 December 2026)

- M `SerialPrograms/Source/NintendoSwitch/Programs/DateManip/NintendoSwitch_DateManip.cpp`, `NintendoSwitch_DateManip.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.cpp`, `PokemonSV_DirectionDetector.h` (with a test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp` (one text)
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-clock-sync.json`

## The Pokémon Center in the west of Mesagoza, in the Auto Story of Scarlet and Violet (29 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`, `PokemonSV_WorldNavigation.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryTools.cpp`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_AutoStory_Segment_10.cpp`, `PokemonSV_AutoStory_Segment_10.h` (with a test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`

## Three Pokémon for the bases of Team Star, in the Auto Story of Scarlet and Violet (30 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryLead.cpp`, `PokemonSV_StoryLead.h` (with tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp` (one text and a test)
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-story-starter.json`

## The Auto Story of Scarlet and Violet stops sooner when its errors change (30 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryRun.cpp`, `PokemonSV_AutoStoryRun.h` (with a test), `PokemonSV_AutoStory.cpp` (one text)
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_GameEntry.cpp` (one picture of the window without an update, not one for each reset)
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-auto-story-services.json`

## Up to the desk of the Pokémon Center of Porto Marinada, in the Auto Story of Scarlet and Violet (1 January 2027)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryRide.cpp` (with a test), `PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_AutoStory_Segment_16.cpp` (since 2 January without the old way)

## Better places to train, in the Auto Story of Scarlet and Violet (2 January 2027)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTrainingTrip.cpp`, `PokemonSV_StoryTrainingTrip.h` (with tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h`, `PokemonSV_StoryRide.cpp`, `PokemonSV_StoryRide.h`, `PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_AutoStory.cpp` (one text)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_{25,27,28,29,30}.cpp`, `PokemonSV_AutoStory_Segment_30.h` (a flight when the player has been there already)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`, `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Map/PokemonSV_MapMenuDetector.cpp`, `PokemonSV_MapMenuDetector.h` (snow on the map is not a menu, with tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`, `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_StoryRide.cpp`, `PokemonSV_StoryTrainingTrip.cpp` (to the desk after a look at the map)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTrainingTrip.cpp`, `PokemonSV_StoryTrainingTrip.h`, `PokemonSV_StoryRide.cpp`, `PokemonSV_AutoStory_Segment_25.cpp`, `PokemonSV_AutoStoryTools.h` (heals before the map opens, and the ride to Medali)
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryKlawf.cpp`, `PokemonSV_StoryKlawf.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_19.cpp`, `PokemonSV_StoryRide.cpp`, `PokemonSV_StoryRide.h`, `PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h` (the way to Klawf and to Artazon along the map)
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-story-starter.json`

## Around a rock on the way to a marker, in the Auto Story of Scarlet and Violet (1 January 2027)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryTools.cpp`, `PokemonSV_StoryRide.cpp`, `PokemonSV_StoryRide.h` (with a test)

## Rides along the map in the desert, in the Auto Story of Scarlet and Violet (1 January 2027)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryRide.cpp`, `PokemonSV_StoryRide.h` (with tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_16.cpp`, `PokemonSV_AutoStory_Segment_18.cpp`, `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h`, `PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_WalkByMap.cpp`, `PokemonSV_WalkByMap.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## The Pokémon of speedrunners, in the Auto Story of Scarlet and Violet (30 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_StoryCatch.cpp`, `PokemonSV_StoryCatch.h` (with tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryLead.cpp`, `PokemonSV_StoryLead.h`, `PokemonSV_WalkByMap.cpp`, `PokemonSV_WalkByMap.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h` (one option), `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-speedrun-catch.json`

## Healing where nobody answers at the desk, in the Auto Story of Scarlet and Violet (30 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_PaldeaMap.cpp`, `PokemonSV_PaldeaMap.h`, `PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryCatch.cpp`, `PokemonSV_StoryLead.cpp`, `PokemonSV_StoryMoves.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_15.cpp` (more time on the way to the base, and it heals before the way back)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.cpp`, `PokemonSV_NormalBattleMenus.h`, `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`, `PokemonSV_WorldNavigation.h` (the menu "Choose next Pokémon")

## Around a rock, and candies with the DLC, in the training of Scarlet and Violet (30 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h` (with tests)

## The bag and a battle that was not lost, in the training of Scarlet and Violet (29 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/PokemonSV_BagDetector.cpp`, `PokemonSV_PokemonSummaryReader.cpp`, `PokemonSV_PokemonSummaryReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryLead.cpp` (with a test)

## Over the low wall in the west of Mesagoza, or through the gate, in the Auto Story of Scarlet and Violet (29 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_10.cpp`, `PokemonSV_AutoStory_Segment_10.h` (with a test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`

## An empty list "Remember Moves" in Scarlet and Violet (29 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/FormHunting/PokemonSV_RememberMove.cpp`, `PokemonSV_RememberMove.h` (with a test)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryMoves.cpp`, `PokemonSV_StoryMoves.h`, `PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`

## Your own starter plays the main story in the Auto Story of Scarlet and Violet (28 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_StoryTeam.cpp`, `PokemonSV_StoryTeam.h`, `PokemonSV_StoryTraining.cpp`, `PokemonSV_StoryTraining.h`, `PokemonSV_StoryMoves.cpp`, `PokemonSV_StoryMoves.h`, `PokemonSV_StoryLead.cpp`, `PokemonSV_StoryLead.h` (with their tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory.cpp`, `PokemonSV_AutoStory.h`, `PokemonSV_AutoStoryTools.cpp`, `PokemonSV_AutoStoryTools.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_10.cpp`, and those of segments 11, 12, 14, 15, 17, 18, 19, 20, 21, 22, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 39 and 40 (their battles go through `run_story_battle()`; with the Gardevoir nothing changes; also the headers of 10, 27 and 31)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Boxes/PokemonSV_CandyRoutines.cpp` (a candy that opens the party at once, without a menu)
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/{nl,de,fr,es,ja,zh}/sv-story-starter.json`

## Flying from the map of Scarlet/Violet at any zoom level (27 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`

## The Auto Story of Scarlet and Violet walks around the rocks to Mesagoza (28 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_WalkByMap.cpp`, `PokemonSV_WalkByMap.h` (with their tests)
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStory_Segment_07.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Trading between two Switches in FireRed and LeafGreen (25 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Trading/PokemonFRLG_TradeBetweenSwitches.cpp`, `PokemonFRLG_TradeBetweenSwitches.h`, `PokemonFRLG_TradePlan.cpp`, `PokemonFRLG_TradePlan.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Trading/PokemonFRLG_DirectCornerReader.cpp`, `PokemonFRLG_DirectCornerReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TradeScreenReader.cpp`, `PokemonFRLG_TradeScreenReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Panels.cpp`, `PokemonFRLG_Tests.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleSystemOption.cpp` (only the first console starts with the setup page's capture card and board)
- M `SerialPrograms/Source/Controllers/ControllerOption.h`, `ControllerSession.cpp`, `PABotBase2/SerialPABotBase2_Connection.cpp`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_BoardReady.cpp` (the setup's check remembers the board itself), `AIPlaysAll_RemotePlay.cpp` (the boards of players 3 and 4 are not remembered as the installation's)
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/frlg-trade-two-switches.json`

## Sword and Shield: the Max Lair, raids, dens and RNG (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchRaidVote.cpp`, `AIPlaysAll_TwitchRaidVote.h`
- A `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_SelectedButtonDetector.cpp`, `NintendoSwitch_SelectedButtonDetector.h`
- A `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_FriendRequestDecline.cpp`, `NintendoSwitch_FriendRequestDecline.h`
- A `SerialPrograms/Source/NintendoSwitch/Programs/DateManip/NintendoSwitch2_CheckedDaySkipper.cpp`, `NintendoSwitch2_CheckedDaySkipper.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_CheckUnitTest.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_DenStarsReader.cpp`, `PokemonSwSh_DenStarsReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/AI/PokemonSwSh_MaxLair_AI_MaxMoveEffect.cpp`, `PokemonSwSh_MaxLair_AI_MaxMoveEffect.h`, `PokemonSwSh_MaxLair_AI_Tests.cpp`, `PokemonSwSh_MaxLair_AI_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_FieldTracker.cpp`, `PokemonSwSh_MaxLair_FieldTracker.h`, `PokemonSwSh_MaxLair_Ore.cpp`, `PokemonSwSh_MaxLair_Ore.h`, `PokemonSwSh_MaxLair_Ore_Tests.cpp`, `PokemonSwSh_MaxLair_Ore_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Options/PokemonSwSh_MaxLair_Options_BallTable.cpp`, `PokemonSwSh_MaxLair_Options_BallTable.h`, `PokemonSwSh_MaxLair_Options_Ore.cpp`, `PokemonSwSh_MaxLair_Options_Ore.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DenHunting/PokemonSwSh_DaySkipperTownMap.cpp`, `PokemonSwSh_DaySkipperTownMap.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/Hosting/PokemonSwSh_RaidBanList.cpp`, `PokemonSwSh_RaidBanList.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_DenRNG.cpp`, `PokemonSwSh_DenRNG.h`, `PokemonSwSh_DenRNG_Tests.cpp`, `PokemonSwSh_DenRNG_Tests.h`, `PokemonSwSh_DenSeedFinder.cpp`, `PokemonSwSh_DenSeedFinder.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_FriendDelete.cpp`, `NintendoSwitch_FriendDelete.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`, `PokemonSwSh_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_DenMonReader.cpp`, `PokemonSwSh_DenMonReader.h`, `PokemonSwSh_RaidLobbyReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/PokemonSwSh_MaxLair_BossFinder.cpp`, `PokemonSwSh_MaxLair_BossFinder.h`, `PokemonSwSh_MaxLair_Standard.cpp`, `PokemonSwSh_MaxLair_Standard.h`, `PokemonSwSh_MaxLair_StrongBoss.cpp`, `PokemonSwSh_MaxLair_StrongBoss.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/AI/PokemonSwSh_MaxLair_AI.h`, `PokemonSwSh_MaxLair_AI_SelectMove.cpp`, `PokemonSwSh_MaxLair_AI_Tools.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_State.cpp`, `PokemonSwSh_MaxLair_State.h`, `PokemonSwSh_MaxLair_StateMachine.cpp`, `PokemonSwSh_MaxLair_StateMachine.h`, `PokemonSwSh_MaxLair_StateTracker.cpp`, `PokemonSwSh_MaxLair_StateTracker.h`, `PokemonSwSh_MaxLair_Stats.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Options/PokemonSwSh_MaxLair_Options.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_Adventure.cpp`, `PokemonSwSh_MaxLair_Run_Adventure.h`, `PokemonSwSh_MaxLair_Run_Battle.cpp`, `PokemonSwSh_MaxLair_Run_CaughtScreen.cpp`, `PokemonSwSh_MaxLair_Run_CaughtScreen.h`, `PokemonSwSh_MaxLair_Run_EnterLobby.cpp`, `PokemonSwSh_MaxLair_Run_EnterLobby.h`, `PokemonSwSh_MaxLair_Run_StartSolo.cpp`, `PokemonSwSh_MaxLair_Run_StartSolo.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.cpp`, `PokemonSwSh_PkmnLib_Battle.h`, `PokemonSwSh_PkmnLib_Matchup.cpp`, `PokemonSwSh_PkmnLib_Matchup.h`, `PokemonSwSh_PkmnLib_Moves.h`, `PokemonSwSh_PkmnLib_Pokemon.cpp`, `PokemonSwSh_PkmnLib_Pokemon.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/PokemonSwSh_RaidItemFarmerOKHO.cpp`, `PokemonSwSh_RaidItemFarmerOKHO.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DenHunting/PokemonSwSh_DaySkipperEU.cpp`, `PokemonSwSh_DaySkipperEU.h`, `PokemonSwSh_DaySkipperJPN-7.8k.cpp`, `PokemonSwSh_DaySkipperJPN-7.8k.h`, `PokemonSwSh_DaySkipperJPN.cpp`, `PokemonSwSh_DaySkipperJPN.h`, `PokemonSwSh_DaySkipperUS.cpp`, `PokemonSwSh_DaySkipperUS.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/Hosting/PokemonSwSh_AutoHost-MultiGame.cpp`, `PokemonSwSh_AutoHost-MultiGame.h`, `PokemonSwSh_AutoHost-Rolling.cpp`, `PokemonSwSh_AutoHost-Rolling.h`, `PokemonSwSh_AutoHost.cpp`, `PokemonSwSh_AutoHost.h`, `PokemonSwSh_AutoHostStats.cpp`, `PokemonSwSh_AutoHostStats.h`, `PokemonSwSh_DenRoller.cpp`, `PokemonSwSh_DenRoller.h`, `PokemonSwSh_LobbyWait.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_OverworldRNG.cpp`, `PokemonSwSh_OverworldRNG.h`, `PokemonSwSh_OverworldRNGOptions.cpp`, `PokemonSwSh_OverworldRNGOptions.h`, `PokemonSwSh_OverworldRNG_Tests.cpp`, `PokemonSwSh_OverworldShinyRNG.cpp`, `PokemonSwSh_OverworldShinyRNG.h`, `PokemonSwSh_ShinyValueFinder.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/ShinyHuntAutonomous/PokemonSwSh_ShinyHuntAutonomous-BerryTree.cpp`, `PokemonSwSh_ShinyHuntAutonomous-BerryTree.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.cpp`, `PokemonSwSh_MaxLairDatabase.h`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `switch-friend-requests.json`, `swsh-berry-tree.json`, `swsh-day-skipper-map.json`, `swsh-den-seed.json`, `swsh-den-stars.json`, `swsh-max-lair-balls.json`, `swsh-max-lair-ore.json`, `swsh-raid-host.json`, `swsh-raid-item-farmer.json`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `swsh-shiny-rng.json`

## Ultra Sun and Ultra Moon: Record My Walk (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/UsumStory/` (all of it), `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/usum-record-my-walk.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DSMemory.cpp`, `AIPlaysAll_3DSMemory.h`, `AIPlaysAll_UsumGame.h`, `AIPlaysAll_UsumRngPrograms.cpp`, `AIPlaysAll_UsumRngPrograms.h`, `Resources/lang/*/3ds-usum-rng.json`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/3DS-TESTING.md`, `docs/HARDWARE-TESTS.md`, `docs/AUTO-STORY-TESTS.md`, `docs/FEATURES.md`, `docs/roadmap/03-what-could-be-added.md`, `CREDITS.md`

## Ultra Sun and Ultra Moon: Shiny RNG and Trainer ID RNG, and a test of the 3DS with a report (28 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UsumRng.cpp`, `AIPlaysAll_UsumRng.h`, `AIPlaysAll_UsumGame.cpp`, `AIPlaysAll_UsumGame.h`, `AIPlaysAll_UsumRngPrograms.cpp`, `AIPlaysAll_UsumRngPrograms.h`, `AIPlaysAll_UsumRng_Tests.cpp`, `AIPlaysAll_3DSMemory.cpp`, `AIPlaysAll_3DSMemory.h`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/3DSRNGTool-MIT.txt`, `Resources/lang/*/3ds-usum-rng.json`, `docs/3DS-TESTING.md`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DSLink.cpp`, `AIPlaysAll_3DSLink.h`, `AIPlaysAll_NetConsoles.cpp` (the test of the connection takes the debugger of Luma3DS too)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`, `AIPlaysAll_ConsoleGuide.cpp`, `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp` (where the address of the 3DS stands)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`

## Shiny Jirachi, the Celebi of Colosseum, and a 3DS or DS with boards built in (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DSLink.cpp`, `AIPlaysAll_3DSLink.h`, `AIPlaysAll_PokemonAgetoCelebi.cpp`, `AIPlaysAll_PokemonAgetoCelebi.h`, `AIPlaysAll_PokemonDS.cpp`, `AIPlaysAll_PokemonDS.h`, `AIPlaysAll_PokemonWishmaker.cpp`, `AIPlaysAll_PokemonWishmaker.h`, `AIPlaysAll_PokemonWishmakerPrograms.cpp`, `AIPlaysAll_PokemonWishmakerPrograms.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AntiCheat.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_AntiCheat.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsAI.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsAI.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsBattle.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsBattle.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsBattleCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsBattleTools.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsBattleTools.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsFight.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsMap.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsMap.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsOperators.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsOperators.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsOperatorsCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsProgram.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsProgram.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsScript.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsScript.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsStrategies.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsStrategies.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsStrategiesCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsWorkshop.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsWorkshop.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ArknightsWorkshopCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DiscordLog.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DiscordLog.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DiscordLog_Tests.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Endfield.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Endfield.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGameWindow.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGameWindow.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhoneGameWindow_Test.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhonePlay.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PhonePlayCheck.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_WindowMouse.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_WindowMouse.h`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/Poke-Controller-Modified-Extension-MIT.txt`, `Resources/lang/*/jirachi-celebi-ds.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DS.h`, `AIPlaysAll_ConsoleGuide.cpp`, `AIPlaysAll_Home.cpp`, `AIPlaysAll_PokemonOrre.cpp`, `AIPlaysAll_SelfTest.cpp`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_WindowVideo.cpp`, `AIPlaysAll_WindowVideo.h`, `ClaudePlays/ClaudePlays_Games.cpp`
- M `SerialPrograms/Source/PanelLists.cpp`, `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Panels.cpp`, `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp` (a line each)
- M `SerialPrograms/cmake/SourceFiles.cmake`

## Sword and Shield: resets, farms, boxes and battles (27 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_KeysAfterRun.cpp`, `AIPlaysAll_KeysAfterRun.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_Camera.cpp`, `PokemonSwSh_Commands_Camera.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxCursorFinder.cpp`, `PokemonSwSh_BoxCursorFinder.h`, `PokemonSwSh_BoxScreenReader.cpp`, `PokemonSwSh_BoxScreenReader.h`, `PokemonSwSh_DialogMenuDetector.cpp`, `PokemonSwSh_DialogMenuDetector.h`, `PokemonSwSh_MarkReader.cpp`, `PokemonSwSh_MarkReader.h`, `PokemonSwSh_MenuRowReader.cpp`, `PokemonSwSh_MenuRowReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Options/PokemonSwSh_WalkDirection.cpp`, `PokemonSwSh_WalkDirection.h`, `PokemonSwSh_WattTraderItems.cpp`, `PokemonSwSh_WattTraderItems.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxNavigation.cpp`, `PokemonSwSh_BoxNavigation.h`, `PokemonSwSh_MarkCheck.cpp`, `PokemonSwSh_MarkCheck.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleConsole.cpp`, `PokemonSwSh_BattleConsole.h`, `PokemonSwSh_BattleRunner.cpp`, `PokemonSwSh_BattleRunner.h`, `PokemonSwSh_BattleScreens.cpp`, `PokemonSwSh_BattleScreens.h`, `PokemonSwSh_BattleTeamTable.cpp`, `PokemonSwSh_BattleTeamTable.h`, `PokemonSwSh_BattleTower.cpp`, `PokemonSwSh_BattleTower.h`, `PokemonSwSh_Battles_Tests.cpp`, `PokemonSwSh_Battles_Tests.h`, `PokemonSwSh_ChampionCup.cpp`, `PokemonSwSh_ChampionCup.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/General/PokemonSwSh_BoxShinyFinder.cpp`, `PokemonSwSh_BoxShinyFinder.h`, `PokemonSwSh_DiggingDuo.cpp`, `PokemonSwSh_DiggingDuo.h`, `PokemonSwSh_MassAttachItems.cpp`, `PokemonSwSh_MassAttachItems.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/NonShinyHunting/PokemonSwSh_StatsReset-Overworld.cpp`, `PokemonSwSh_StatsReset-Overworld.h`, `PokemonSwSh_StatsResetCheck.cpp`, `PokemonSwSh_StatsResetCheck.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/de.json`, `es.json`, `fr.json`, `ja.json`, `nl.json`, `zh.json`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`, `PokemonSwSh_Settings.cpp`, `PokemonSwSh_Settings.h`, `PokemonSwSh_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxEggDetector.cpp`, `PokemonSwSh_BoxEggDetector.h`, `PokemonSwSh_BoxNatureDetector.cpp`, `PokemonSwSh_BoxNatureDetector.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DateSpamFarmers/PokemonSwSh_DateSpam-BerryFarmer2.cpp`, `PokemonSwSh_DateSpam-BerryFarmer2.h`, `PokemonSwSh_DateSpam-WattTraderFarmer.cpp`, `PokemonSwSh_DateSpam-WattTraderFarmer.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/NonShinyHunting/PokemonSwSh_StatsReset-Calyrex.cpp`, `PokemonSwSh_StatsReset-Calyrex.h`, `PokemonSwSh_StatsReset-Moltres.cpp`, `PokemonSwSh_StatsReset-Moltres.h`, `PokemonSwSh_StatsReset-Regi.cpp`, `PokemonSwSh_StatsReset-Regi.h`, `PokemonSwSh_StatsReset.cpp`, `PokemonSwSh_StatsReset.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/OverworldBot/PokemonSwSh_OverworldTrigger.cpp`, `PokemonSwSh_ShinyHuntAutonomous-Overworld.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/QoLMacros/PokemonSwSh_FastCodeEntry.cpp`, `PokemonSwSh_FastCodeEntry.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_DailyHighlightRNG.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/ShinyHuntAutonomous/PokemonSwSh_ShinyHuntAutonomous-StrongSpawn.cpp`, `PokemonSwSh_ShinyHuntAutonomous-StrongSpawn.h`, `PokemonSwSh_ShinyHuntAutonomous-Whistling.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/`: `swsh-apricorns.json`, `swsh-battles.json`, `swsh-box-shinies.json`, `swsh-camera.json`, `swsh-code-keyboard.json`, `swsh-digging-duo.json`, `swsh-mass-attach-items.json`, `swsh-stats-reset.json`, `swsh-strong-spawn.json`, `swsh-watt-trader-items.json`

## Pokémon Showdown (28 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/Showdown/` (`Showdown.cpp`, `Showdown.h`, `Showdown_Battle.*`, `Showdown_Client.*`, `Showdown_Damage.cpp`, `Showdown_Dex.*`, `Showdown_Helper.*`, `Showdown_Moves.cpp`, `Showdown_Names.h`, `Showdown_Player.*`, `Showdown_PlayerTests.cpp`, `Showdown_Search.*`, `Showdown_Team.*`, `Showdown_Tests.*`, `Showdown_Tracker.*`, `Showdown_WebSocket.*`)
- A `SerialPrograms/Source/AIPlaysAll/Resources/showdown/` (made by `Tools/ShowdownData`), M `SerialPrograms/Source/AIPlaysAll/Resources/aiplaysall.qrc`
- A `SerialPrograms/Tools/ShowdownData/`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/Pokemon-Showdown-MIT.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/showdown.json`
- A `docs/SHOWDOWN.md`
- M `SerialPrograms/Source/PanelLists.cpp` (one tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`, `AIPlaysAll_SelfTest.cpp`

## Fate/Grand Order on the Android phone (25 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/FateGrandOrder/` (`FateGrandOrder.cpp`, `FateGrandOrder.h`, `FateGrandOrder_Bot.cpp`, `FateGrandOrder_Bot.h`, `FateGrandOrder_Command.cpp`, `FateGrandOrder_Command.h`, `FateGrandOrder_PictureList.cpp`, `FateGrandOrder_Places.h`, `FateGrandOrder_Tests.cpp`, `FateGrandOrder_Tests.h`, `FateGrandOrder_Vision.cpp`, `FateGrandOrder_Vision.h`)
- A `SerialPrograms/Source/AIPlaysAll/Licenses/FGA-MIT.txt`, `FGA-Modified-MIT.txt` (27 December 2026)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/fate-grand-order.json`, `fate-grand-order-more.json` (27 December 2026)
- M `SerialPrograms/Source/PanelLists.cpp` (one tile)
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, M `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`, `AIPlaysAll_PhoneGame.cpp`

## Sword and Shield: calculated shinies (26 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_OverworldRNG.cpp`, `PokemonSwSh_OverworldRNG.h`, `PokemonSwSh_OverworldRNG_Tests.cpp`, `PokemonSwSh_OverworldRNG_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_OverworldRNGOptions.cpp`, `PokemonSwSh_OverworldRNGOptions.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_OverworldShinyRNG.cpp`, `PokemonSwSh_OverworldShinyRNG.h`
- A `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_ShinyValueFinder.cpp`, `PokemonSwSh_ShinyValueFinder.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`, `PokemonSwSh_Tests.cpp`
- M `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/swsh-shiny-rng.json`
- A `docs/SWSH-SHINY-RNG.md`

## Qt 6.12.1 (28 December 2026)

Not counted in the table above.

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_QtFaults.cpp`, `AIPlaysAll_QtFaults.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`
- M `SerialPrograms/Source/CommonFramework/Main.cpp`, `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp` (`Qt::Desktop` is deprecated)
- M `3rdParty/FFmpeg-9.0/` (was `3rdParty/FFmpeg-7.1/`)

## The Emerald AutoStory up to Norman (26 December 2026)

- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.cpp`, `PokemonRSE_AutoStory.h`, `PokemonRSE_AutoStoryData.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.cpp`, `PokemonRSE_AutoStoryBattle.h`, `PokemonRSE_AutoStoryBattle_Tests.cpp`, `PokemonRSE_AutoStoryBattle_Tests.h`, `PokemonRSE_AutoStoryFight.h` (which move, also used by the simulation)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryMapsData.h` (generated), `PokemonRSE_AutoStoryMenus.cpp`, `PokemonRSE_AutoStoryMenus.h`, `PokemonRSE_AutoStoryRuntime.cpp`, `PokemonRSE_AutoStoryRuntime.h`, `PokemonRSE_AutoStoryScenes.cpp`, `PokemonRSE_AutoStoryScenes.h`, `PokemonRSE_AutoStoryWalk.cpp`, `PokemonRSE_AutoStoryWalk.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMaps.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.cpp`, `PokemonFRLG_AutoStoryPlace.h`, `PokemonFRLG_AutoStoryMapsData.h` (generated; the place on the map, for both games)
- A `SerialPrograms/Tools/FRLGStoryGen/Source/EmeraldScript.*`, `EmeraldWorld*.*`, `Replay.*` (the game's scripts played), `Sim_Rse*.*` (its battles), `SpecEmeraldHelpers.h`, `Spec_EmeraldHelpers.cpp`, `Spec_EmeraldChapter2.cpp` to `Spec_EmeraldChapter5.cpp`
- M `SerialPrograms/Tools/FRLGStoryGen/Source/Engine.*`, `MapShades.cpp`, `Render.*`, `Sim.*`, `Spec_Emerald.cpp`, `Story.*`, `Story_Steps.cpp`, `main.cpp`, `CMakeLists.txt`, `README.md`
- M `SerialPrograms/cmake/SourceFiles.cmake`, `.github/workflows/frlg-storygen.yml`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/rse-autostory.json`

## The Auto Story of Emerald, Sword and Shield and Legends: Z-A tells more (28 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryShown.cpp`, `PokemonFRLG_AutoStoryShown.h` (with their tests)
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp`, `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Tests.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.cpp`, `PokemonRSE_AutoStory.h`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStory.cpp`, `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStory.cpp`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PartCounts.h`, `SerialPrograms/cmake/SourceFiles.cmake`

## Ruby and Sapphire: training places for the Level Trainer (27 December 2026)

- A `SerialPrograms/Tools/FRLGStoryGen/Source/Spec_Ruby.cpp`, `SpecRuby.h`
- M `SerialPrograms/Tools/FRLGStoryGen/Source/Decomp.*`, `Generate.*`, `MapShades.cpp`, `Render.cpp`, `Spec_Chapters00to02.cpp`, `main.cpp`, `CMakeLists.txt`, `README.md`
- M `.github/workflows/frlg-storygen.yml`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.*`, `PokemonRSE_AutoStoryMenus.cpp`, `PokemonRSE_AutoStoryRuntime.*`, `PokemonRSE_AutoStoryScenes.cpp`, `PokemonRSE_AutoStoryWalk.cpp` (the same steps with the screens of Ruby and Sapphire)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/rse-species.json`

## Ruby and Sapphire: the Auto Story (January 2027)

- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.cpp`, `PokemonRSE_AutoStory.h` (one program with the option *Game*)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryDataRS.h`, `PokemonRSE_AutoStoryMapsDataRS.h` (generated)
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryPicture_Tests.cpp`, `PokemonRSE_AutoStoryPicture_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.*`, `PokemonRSE_AutoStoryBattle_Tests.*`, `PokemonRSE_AutoStoryMenus.*`, `PokemonRSE_AutoStoryRuntime.*`, `PokemonRSE_AutoStoryWalk.*`, `PokemonRSE_AutoStoryScenes.*`, `PokemonRSE_AutoStoryFight.h`, `PokemonRSE_AutoStoryData.h`, `PokemonRSE_AutoStoryMapsData.h` (the last two generated)
- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Panels.cpp`, `PokemonRSE_Tests.cpp`, `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryShown.*`, `PokemonFRLG_AutoStoryMaps.h`, `PokemonFRLG_AutoStoryPlace.*`, `PokemonFRLG_AutoStoryScroll.*`
- The generator, which makes the routes of the three games: A, M `SerialPrograms/Tools/FRLGStoryGen/`; M `.github/workflows/frlg-storygen.yml`, `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainerDataRS.h`, `PokemonRSE_LevelTrainerMapsDataRS.h` (generated)
- The options of a program without those that its page hides: M `Common/Cpp/Options/BatchOption.cpp`, `BatchOption.h`, `SerialPrograms/Source/PanelLists.cpp`
- The load menu on a strongly compressed picture: M `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_LoadMenuDetector.cpp`, `PokemonRSE_DrawnScreens_Tests.cpp`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Twitch.cpp`, `AIPlaysAll_TwitchStream.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/rse-autostory.json`, `commentary-fight.json`, `commentary-fight-talk.json`
- Whoever reads a screen of Ruby, Sapphire or Emerald says which game it is: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonWishmakerPrograms.cpp`, `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_RubySapphireEmerald.cpp`, `SerialPrograms/Source/VideoGames/PokemonRSE/Inference/PokemonRSE_FoeNameReader.cpp`, `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_BerryBlender.cpp`, `PokemonRSE_LevelTrainer.cpp`, `PokemonRSE_LightBallFarmer.cpp`, `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_RngSession.cpp`, `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt.cpp`, `PokemonRSE_RoamerReset.cpp`, `PokemonRSE_ShinyHunt-RockSmash.cpp`

## Legends: Arceus: the Auto Story (29 December 2026)

- A `SerialPrograms/Source/VideoGames/PokemonLA/Programs/AutoStory/PokemonLA_AutoStory.*`, `PokemonLA_AutoStoryAnswers.*`, `PokemonLA_AutoStoryBattle.*`, `PokemonLA_AutoStoryConsole.*`, `PokemonLA_AutoStoryData.*`, `PokemonLA_AutoStoryRun.*`, `PokemonLA_AutoStory_Tests.*`
- A `SerialPrograms/Source/VideoGames/PokemonLA/Inference/Map/PokemonLA_MissionReader.*`, `PokemonLA_RegionMapReader.*`, `SerialPrograms/Source/VideoGames/PokemonLA/Inference/Objects/PokemonLA_MissionMarkerDetector.*`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_LegendsArceusHands.h`, M `ClaudePlays_LegendsArceus.cpp` (its walking and battle routines, for the story too)
- M `SerialPrograms/Source/VideoGames/PokemonLA/PokemonLA_Panels.cpp`, `PokemonLA_Tests.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/la-autostory.json`, `docs/LA-AUTOSTORY.md`, `.github/scripts/la_story_guide.py`

## A steady picture on the stream (29 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_StreamFrames.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_DirectStream.cpp`, `AIPlaysAll_DirectStreamScene.cpp`, `AIPlaysAll_DirectStreamScene.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CardClaim.cpp`, `AIPlaysAll_CardClaim.h`, `AIPlaysAll_Setup.cpp` (`LiveInput`)
- M `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/STREAMING.md`

## Auto Story for Pokémon Platinum (1 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/DsStory/` (all of it)
- A `SerialPrograms/Source/AIPlaysAll/Resources/ds-story/platinum.json` (made by the generator), `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/platinum-auto-story.json`, `SerialPrograms/Source/AIPlaysAll/Licenses/libretro-MIT.txt`
- A `docs/PLATINUM-AUTOSTORY.md` (made by the generator)
- A in `SerialPrograms/Tools/SinnohStoryGen/Source/`: what reads, plays and writes Platinum (`Assembler.*`, `BattleData.cpp`, `Decomp_Platinum.cpp`, `DistortionWorld.*`, `DsStoryJson.cpp`, `Platinum*`, `ScriptCommandsPlatinum.inc`, `World_Distortion.cpp`, `World_Platinum*.cpp`); M the files it shares with Diamond, whose output stays the same
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonDS.cpp`, `AIPlaysAll_PokemonDS.h` (the program in the tile), `SerialPrograms/Source/AIPlaysAll/Resources/aiplaysall.qrc`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`, `.github/workflows/sinnoh-storygen.yml`

## The Auto Story of Brilliant Diamond and Shining Pearl (29 December 2026)

- A `SerialPrograms/Source/PokemonBDSP/Programs/AutoStory/` (the program, its checkpoints in `StoryData/`, its maps in `MapData/`, its simulation in `Simulation/`, with their tests)
- A `SerialPrograms/Source/Pokemon/Navigation/` (walks on a map of tiles, with their tests)
- A new files in `SerialPrograms/Source/Pokemon/AutoStory/` (what this story shares with the others)
- A `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_HomeScreenObserver.*`, `NintendoSwitch_HomeTileReader.*`, `SerialPrograms/Source/NintendoSwitch/Programs/MenuCursor/`
- A `SerialPrograms/Source/Pokemon/Options/Pokemon_GameLanguages.*`, `SerialPrograms/Source/PokemonBDSP/Inference/PokemonBDSP_NameListDetector.*`, `PokemonBDSP_TransitionWatchers.*`, `SerialPrograms/Source/PokemonBDSP/Options/PokemonBDSP_PlayerModelOption.*`
- A `SerialPrograms/Tools/SinnohStoryGen/` (the generator of the story from 02.01 on, its maps and its guide)
- A `docs/BDSP-AUTOSTORY.md`, `docs/images/bdsp-autostory/`, `.github/workflows/sinnoh-storygen.yml`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/bdsp-auto-story.json`
- M `SerialPrograms/Source/PokemonBDSP/Inference/PokemonBDSP_MenuDetector.cpp`, `SerialPrograms/Source/PokemonBDSP/PokemonBDSP_Panels.cpp`, `PokemonBDSP_Tests.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.cpp`, `NintendoSwitch_SystemKeyboardDetector.h`, `SerialPrograms/Source/Pokemon/AutoStory/Pokemon_AutoStory_Tests.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TestImageColors.cpp`
- M `SerialPrograms/CMakeLists.txt`, `SerialPrograms/cmake/SourceFiles.cmake`, `.github/workflows/aiplaysall-windows.yml`, `.github/workflows/aiplaysall-linux-mac.yml`

## The window with the cross (29 December 2026)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h` (the pages Now, Games, a game, Together, the link trade, Devices, a console, Runs and Settings, the side bar, and *Say what you want*; read by `AIPlaysAll_Setup.cpp`)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ScreenErrors.h` (a program that could not start tells it on its page instead of in a window)
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Now.h`, M `ClaudePlays_Orders.cpp` (what the AI thinks and presses now, for that page)
- *Stop* and *Close* for a console that is not opened first: M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp`, `ProgramSession.h` (`request_stop()`), `Main.cpp` (the command `stop-program`), `Windows/MainWindow.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.cpp`, `AIPlaysAll_Instances.h`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `AIPlaysAll_Host.cpp`, `AIPlaysAll_Instances.cpp`, `AIPlaysAll_Instances.h` (what an installation plays, for the other windows), `AIPlaysAll_CaptureCards.cpp`, `AIPlaysAll_Firmware.cpp`, `AIPlaysAll_SelfTest.cpp` (the interface test goes along the new pages)
- M `SerialPrograms/Source/CommonFramework/Main.cpp` (`--new-design-pictures <folder>`), `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- The page Settings asks for a newer build when it opens, in every installation: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateDialog.cpp`, `AIPlaysAll_UpdateDialog.h`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `AIPlaysAll_SelfTest.cpp`, `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- *Live* on the side bar of every console while one of them streams, and no old picture when another console is shown: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- M `SerialPrograms/Source/ComputerPrograms/Framework/ComputerProgramWidget.cpp`, `SerialPrograms/Source/GameConsole/UI/ConsoleProgramWidget.cpp`, `MultiConsoleProgramWidget.cpp` (no loose window for an error that the page shows)
- M `.github/workflows/aiplaysall-windows.yml` (the pages test: `--new-design-pictures`)
- The look, the language, *Start with Windows*, *Go on after a restart* and *Keep the screen on* are the same in every installation: A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SharedSettings.cpp`, `AIPlaysAll_SharedSettings.h`; M `SerialPrograms/Source/CommonFramework/Main.cpp`, `GlobalSettingsPanel.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.cpp` (its checks), `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/resume-after-restart.json`, `SerialPrograms/cmake/SourceFiles.cmake`
- A test, or a start with `--no-devices`, opens no board, capture card, phone or console on the network: M `SerialPrograms/Source/Controllers/ControllerSession.cpp`, `PABotBase2/SerialPABotBase2_Descriptor.cpp`, `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_Camera.cpp`, `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioSession.cpp`, `SerialPrograms/Source/NintendoSwitch/Controllers/SysbotBase/SysbotBase_Descriptor.cpp`, `SerialPrograms/Source/CommonFramework/Main.cpp`, `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.cpp`, `AIPlaysAll_Firmware.cpp`, `AIPlaysAll_Mobile.cpp`, `AIPlaysAll_PhoneUsb.cpp`, `AIPlaysAll_SwitchPiController.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/newdesign.json`, M `SerialPrograms/cmake/SourceFiles.cmake`
- The panel of the update grows while it downloads, so its buttons stay in sight: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Panel.cpp`, `AIPlaysAll_Panel.h`, `AIPlaysAll_SelfTest.cpp`
- What went wrong stays inside its panel on Runs, and the card of a console whose window is not on the screen is no longer grey on Devices: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`; "Auto Story" instead of "Autostory" in three errors of Scarlet and Violet: M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryRun.cpp`, `PokemonSV_AutoStoryTools.cpp`
- The badges of a game with many of them leave room for the text next to them, and the timeline has the colours of the look: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp` (its test looks at every page in all languages for texts over each other)

## Auto Story for Pokémon Red, Blue, Yellow, Gold, Silver and Crystal (1 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/GameBoyStory/` (all of it)
- A `SerialPrograms/Tools/GBStoryGen/` (all of it), `.github/workflows/gb-storygen.yml`, `docs/RBY-AUTOSTORY.md`, `docs/GSC-AUTOSTORY.md`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/gameboy-autostory.json`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_RedBlueYellow*`, `ClaudePlays_GoldSilverCrystal*` (walking, healing, shopping and what the battle needs, for AI Plays too)
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_BattleBrain.cpp`, `ClaudePlays_BattleBrain_Tests.cpp`, `ClaudePlays_Games.cpp`, `ClaudePlays_Program.cpp` (the program in the two lists), `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`, `SerialPrograms/CMakeLists.txt` (`AIPLAYSALL_GB_PLAY`, off by default)

## Brilliant Diamond and Shining Pearl: the RNG state from fewer blinks (1 January 2027)

Pokémon Automation's #2266 and #2275, with tests.

- M `SerialPrograms/Source/Pokemon/Pokemon_BdspRng.cpp`, `SerialPrograms/Source/PokemonBDSP/Rng/PokemonBDSP_BlinkRecovery.h`
- M `SerialPrograms/Source/PokemonBDSP/Rng/PokemonBDSP_BlinkRecovery_Tests.cpp`, `SerialPrograms/Source/PokemonBDSP/Programs/RngManipulation/PokemonBDSP_StaticSpots_Tests.cpp`
- M `CHANGES.md`, `CHANGED-FILES.md`, `docs/HARDWARE-TESTS.md`

## Collection: what you have and miss in every Pokémon game (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Collection.cpp`, `AIPlaysAll_Collection.h`, `AIPlaysAll_CollectionData.cpp`, `AIPlaysAll_CollectionData.h`, `AIPlaysAll_CollectionImport.cpp`, `AIPlaysAll_CollectionImport.h`, `AIPlaysAll_CollectionRoom.h`, `AIPlaysAll_CollectionWays.cpp`, `AIPlaysAll_CollectionWays.h`
- A `SerialPrograms/Source/Pokemon/Pokemon_TradeGuide.cpp`, `Pokemon_TradeGuide.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/collection/collection.json`, `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/collection.json`, `SerialPrograms/Tools/CollectionGen/`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_SelfTest.cpp`, `Resources/aiplaysall.qrc`, `GameBoyStory/GameBoyStory_Program.cpp`
- M `SerialPrograms/Source/PanelLists.cpp`, `PanelLists.h`, `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`, `SerialPrograms/CMakeLists.txt` (`/bigobj` for `AIPlaysAll_Setup.cpp`)
- M `SerialPrograms/Source/Pokemon/Pokemon_Notification.cpp`, and in `SerialPrograms/Source/VideoGames`: `PokemonHome/Programs/PokemonHome_BoxSorter.cpp`, `PokemonHome_BoxSorterLivingDex.cpp`, `PokemonSV/Programs/Boxes/PokemonSV_BoxSorter.cpp`, `PokemonLZA/Programs/PokemonLZA_BoxSorter.cpp`, `PokemonLA/Programs/AutoStory/PokemonLA_AutoStoryConsole.cpp`, `PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxSorter.cpp`, `PokemonFRLG_BoxSorterLivingDex.cpp`, `PokemonFRLG/Programs/Farming/PokemonFRLG_OakChallenge.cpp`, `PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp`, `PokemonFRLG_AutoStoryTools.cpp`, `PokemonFRLG_AutoStoryTools.h`
- M `CHANGES.md`, `CHANGED-FILES.md`, `CREDITS.md`, `docs/FEATURES.md`, `docs/HARDWARE-TESTS.md`, `docs/roadmap/03-what-could-be-added.md`

## Every game under its own console (1 January 2027)

- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `GlobalSettingsPanel.h` (PlayStation, PlayStation 2, GameCube, Nintendo 64 and Dreamcast as consoles), `SerialPrograms/Source/PanelLists.cpp` (the consoles of a program)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`, `AIPlaysAll_Home.h`, `AIPlaysAll_Language.cpp`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_ConsoleGuide.cpp`, `AIPlaysAll_ConsoleGuide.h`, `AIPlaysAll_OldSettings.cpp`, `AIPlaysAll_OldSettings.h`, `AIPlaysAll_Resume.cpp`, `AIPlaysAll_SelfTest.cpp`, `AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DS.h`, `AIPlaysAll_3DSPokemon.cpp`, `AIPlaysAll_UsumRngPrograms.cpp`
- M `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.cpp`, `ClaudePlays_Consoles.h`, `ClaudePlays_Games.cpp`, `ClaudePlays_Games.h`, `ClaudePlays_Program.cpp`, `ClaudePlays_Calibrate.cpp`, `ClaudePlays_KnownGames.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/consoles-by-maker.json`, M `*.json`, `3ds-pokemon.json` and `3ds-usum-rng.json` there
- M `docs/CONSOLES.md`, `docs/3DS-TESTING.md`, `.github/ISSUE_TEMPLATE/bug_report.yml`
- No empty list of games next to the first step of the setup, and the page with the consoles says which installation changes: M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`; A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/change-console.json`

## Closing a program while its video is opened again (2 January 2027)

- M `Common/Qt/Redispatch.cpp`, `Redispatch.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `VideoSession.h` (Pokémon Automation's #2317: no command is taken once it closes)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.cpp`

## Taken from Pokémon Automation: drawing less, the type Water in HOME (1 January 2027)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/UI/VideoOverlayWidget.cpp`, `VideoOverlayWidget.h`, `VideoOverlayDrawer.cpp`, `VideoOverlayDrawer.h`, `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoOverlayTypes.h` (#2271)
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioPipelineOptions.h`, `UI/AudioDisplayWidget.cpp`, `UI/AudioDisplayWidget.h` (#2287), and with this fork's own fix also `Spectrum/AudioSpectrumHolder.cpp`, `Spectrum/AudioSpectrumHolder.h`
- M `SerialPrograms/Source/Pokemon/Inference/Pokemon_TypeReader.cpp`, `SerialPrograms/Source/VideoGames/PokemonHome/Inference/PokemonHome_SummaryReader.cpp`, `PokemonHome_SummaryReader.h`, `SerialPrograms/Source/VideoGames/PokemonHome/Programs/PokemonHome_BoxNavigation.cpp`, and three new test pictures in the other readers of `SerialPrograms/Source/VideoGames/PokemonHome/Inference/` (#2252)
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/upstream-sync-jan1.json`
- M `.github/workflows/aiplaysall-windows.yml`, `aiplaysall-linux-mac.yml` (the test pictures at v2.1.0)

## No loose threads any more: they can hang the program at Stop on Windows (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PoolThread.cpp`, `AIPlaysAll_PoolThread.h`, `AIPlaysAll_PoolThread_Tests.cpp`, `.github/scripts/check_threads.py` (used by `.github/workflows/tabs.yml`)
- M every file in `SerialPrograms/Source/AIPlaysAll/` that started a `std::thread`; `SerialPrograms/Source/Controllers/ControllerSession_Tests.cpp`, `PABotBase2/PABotBase2_DeviceHandle_Tests.cpp`; `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_SlotMachineRng.cpp`, `PokemonFRLG_SlotMachineSession.cpp`
- M `CLAUDE.md`, `SerialPrograms/Source/AIPlaysAll/ISSUES.md`, `docs/HARDWARE-TESTS.md`, `docs/roadmap/04-modernize-or-replace.md`

## The picture of an older 3DS or 2DS: ChirunoMod (1 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DSChiruno.cpp`, `AIPlaysAll_3DSChiruno.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DS.h`, `AIPlaysAll_3DSLink.cpp`, `AIPlaysAll_3DSLink.h`, `AIPlaysAll_3DSPokemonAdapter.h`, `AIPlaysAll_3DSPokemonHunt.cpp`, `AIPlaysAll_3DSPokemonHunt.h`, `AIPlaysAll_ConsoleGuide.cpp`, `AIPlaysAll_NetConsoles.cpp`, `AIPlaysAll_Setup.cpp`, `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/3ds-chirunomod.json`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/3DS-TESTING.md`, `docs/CONSOLES.md`, `docs/HARDWARE-TESTS.md`, `docs/roadmap/03-what-could-be-added.md`, `CREDITS.md`

## The page with the programs shows the console that is played over the network (1 January 2027)

- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DSLink.cpp`, `AIPlaysAll_3DSLink.h`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/network-page.json`
- M `docs/3DS-TESTING.md`, `docs/HARDWARE-TESTS.md`

## The picture of the 3DS on the page all the time, and clearer messages (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DSLive.cpp`, `AIPlaysAll_3DSLive.h`, `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/3ds-live-picture.json`, `3ds-luma.json`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_3DS.cpp`, `AIPlaysAll_3DSLink.cpp`, `AIPlaysAll_3DSLink.h`, `AIPlaysAll_3DSMemory.cpp`, `AIPlaysAll_3DSMemory.h`, `AIPlaysAll_ErrorHelp.cpp`, `AIPlaysAll_NetConsoles.cpp`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_SettingsSearch.cpp`, `AIPlaysAll_Setup.cpp`, `AIPlaysAll_Setup.h`, `AIPlaysAll_UsumGame.cpp`, `AIPlaysAll_UsumRngPrograms.cpp`, `AIPlaysAll_UsumRng_Tests.cpp`, `Resources/lang/*/3ds-chirunomod.json`, `3ds-usum-rng.json`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`, `GlobalSettingsPanel.h` (`N3DS_LIVE_PICTURE`), `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/3DS-TESTING.md`, `docs/CONSOLES.md`, `docs/HARDWARE-STATUS.md`, `docs/HARDWARE-TESTS.md`

## The trade helper (2 January 2027)

- A `SerialPrograms/Source/Pokemon/Pokemon_TradeGuide.cpp`, `Pokemon_TradeGuide.h`, `Pokemon_TradePlanner.cpp`, `Pokemon_TradePlanner.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TradeCollection.cpp`, `AIPlaysAll_TradeCollection.h`
- A `SerialPrograms/Source/NintendoSwitch/Programs/LinkTrade/NintendoSwitch_TradeHelperProgram.cpp`, `NintendoSwitch_TradeHelperProgram.h`
- A `SerialPrograms/Source/VideoGames/PokemonSV/Programs/Trading/PokemonSV_TradeHelper.cpp`, `PokemonSV_TradeHelper.h`, M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`, `PokemonSV_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/Trading/PokemonLZA_TradeHelper.cpp`, `PokemonLZA_TradeHelper.h`, M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Trading/PokemonFRLG_TradeBetweenSwitches.cpp`, `PokemonFRLG_TradeBetweenSwitches.h`, `PokemonFRLG_TradePlan.cpp`, `PokemonFRLG_TradePlan.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/trade-helper.json`, M `frlg-trade-two-switches.json` there
- M `docs/FEATURES.md`, `docs/HARDWARE-TESTS.md`, `docs/roadmap/03-what-could-be-added.md`, `CREDITS.md`

## Copies of your saves: a list to go back from, and a modded Switch (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SaveBackupPanel.cpp`, `AIPlaysAll_SaveBackupPanel.h`, `AIPlaysAll_SwitchSaves.cpp`, `AIPlaysAll_SwitchSaves.h`, `AIPlaysAll_Ftp.cpp`, `AIPlaysAll_Ftp.h`
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SaveBackup.cpp`, `AIPlaysAll_SaveBackup.h`, `AIPlaysAll_MgbaBuiltIn.cpp`, `AIPlaysAll_MgbaBuiltIn.h`, `AIPlaysAll_MgbaCore.cpp`, `AIPlaysAll_MgbaCore.h`, `AIPlaysAll_Setup.cpp` (the check of the panel)
- M `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/save-backup.json`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_GameEntry.cpp` (`close_game_from_home()` waits for the copy of a modded Switch)
- M `SerialPrograms/Source/CommonFramework/Main.cpp`, `GlobalSettingsPanel.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/FEATURES.md`, `docs/HARDWARE-TESTS.md`

## How long a program still takes (2 January 2027)

- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TimeLeft.cpp`, `AIPlaysAll_TimeLeft.h`
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp` (`AIPlaysAll::TimeLeft::run_started()` and `run_ended()`)
- M `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_RunStats.cpp`, `AIPlaysAll_RunStats.h`, `AIPlaysAll_StoryProgress.cpp`, `AIPlaysAll_HuntPace.cpp`, `AIPlaysAll_PokemonGoDaily.cpp`, `AIPlaysAll_NewRooms.h`, `AIPlaysAll_Setup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/*/time-left.json`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`, `SerialPrograms/cmake/SourceFiles.cmake`
- M `docs/FEATURES.md`, `docs/HARDWARE-TESTS.md`

## The type of the Switch is no longer read while the HOME menu closes (2 January 2027)

- M `SerialPrograms/Source/NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.cpp`, `NintendoSwitch_HomeMenuDetector.h` (with their tests), `NintendoSwitch_ConsoleTypeDetector.h`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `docs/HARDWARE-TESTS.md`

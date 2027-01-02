/*  Unit Test Runner
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Concurrency/PeriodicRunner_Tests.h"
#include "Common/Cpp/Concurrency/VirtualClock_Tests.h"
#include "Common/Cpp/Containers/MemoryPool_Tests.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/ExpressionEvaluator_Tests.h"
#include "Common/Cpp/HttpServer/HttpServer_Tests.h"
#include "Common/Cpp/Json/JsonTools_Tests.h"
#include "Common/Cpp/ListenerSet.h"
#include "Common/Cpp/Mcp/McpServer_Tests.h"
#include "Common/Cpp/MoveOnlyFunction_Tests.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Sockets/ServerSocket_Tests.h"
#include "Common/Cpp/Sockets/Sockets_Tests.h"
#include "CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink_Tests.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_StoryRun.h"
#include "Controllers/MgbaLink/MgbaLink_Keys_Tests.h"
#include "Controllers/MgbaLink/MgbaLink_KeySender_Tests.h"
#include "Controllers/MgbaLink/MgbaLink_Tests.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_KeyMap_Tests.h"
#include "Common/Cpp/TestRunners/TestImageDistortionManager.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Qt/QtThreadPool_Tests.h"
#include "Kernels/Kernels_Tests.h"
#include "Pokemon/AutoStory/Pokemon_AutoStory_Tests.h"
#include "Pokemon/Navigation/Pokemon_Navigation_Tests.h"
#include "Pokemon/Pokemon_TradeGuide.h"
#include "Pokemon/Pokemon_TradePlanner.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_BattleBrain.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Challenge.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_DualScreen.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Orders.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_GoldSilverCrystal.h"
#include "AIPlaysAll/AIPlaysAll_WindowTouch.h"
#include "AIPlaysAll/AIPlaysAll_Speaker.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_EasyStart.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Emulator.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Expert.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_GameRules.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_BrilliantDiamond.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_LegendsArceus.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_LegendsZA.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_RubySapphireEmerald.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_ScarletViolet.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_SwordShield.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_ScreenExperts.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_TilePath.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_LinksAwakening.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_MarioLand.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_Metroid2.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_RedBlueYellow.h"
#include "AIPlaysAll/ClaudePlays/GameBoy/ClaudePlays_TradingCardGame.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Rounds.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Sees_Tests.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Trials.h"
#include "AIPlaysAll/AIPlaysAll_FrameReplay.h"
#include "AIPlaysAll/AIPlaysAll_TestImageColors.h"
#include "AIPlaysAll/AIPlaysAll_TesterPictures.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/AIPlaysAll_Gen2Memory.h"
#include "AIPlaysAll/AIPlaysAll_Gen2Shiny.h"
#include "AIPlaysAll/DsStory/DsStory_Battle.h"
#include "AIPlaysAll/DsStory/DsStory_Emulator.h"
#include "AIPlaysAll/DsStory/DsStory_Memory.h"
#include "AIPlaysAll/DsStory/DsStory_Menus.h"
#include "AIPlaysAll/DsStory/DsStory_Program.h"
#include "AIPlaysAll/DsStory/DsStory_Runner.h"
#include "AIPlaysAll/GameBoyStory/GameBoyStory_Tests.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_Collection.h"
#include "AIPlaysAll/AIPlaysAll_CollectionData.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "AIPlaysAll/AIPlaysAll_CollectionWays.h"
#include "AIPlaysAll/AIPlaysAll_HuntLog.h"
#include "AIPlaysAll/AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll/AIPlaysAll_SwitchSaves.h"
#include "AIPlaysAll/AIPlaysAll_HuntOverview.h"
#include "AIPlaysAll/AIPlaysAll_HuntPace.h"
#include "AIPlaysAll/AIPlaysAll_TimeLeft.h"
#include "AIPlaysAll/AIPlaysAll_ShinyFilter.h"
#include "AIPlaysAll/AIPlaysAll_LASeedFinder.h"
#include "AIPlaysAll/AIPlaysAll_SwitchBoxes.h"
#include "AIPlaysAll/AIPlaysAll_ButtonWatch.h"
#include "AIPlaysAll/AIPlaysAll_ErrorHelp.h"
#include "AIPlaysAll/AIPlaysAll_GraphicsWatch.h"
#include "AIPlaysAll/AIPlaysAll_WiredFallback.h"
#include "AIPlaysAll/AIPlaysAll_LetGo.h"
#include "AIPlaysAll/AIPlaysAll_Favorites.h"
#include "AIPlaysAll/AIPlaysAll_Switch2Wireless.h"
#include "AIPlaysAll/AIPlaysAll_SwitchWake.h"
#include "AIPlaysAll/AIPlaysAll_SwShRngMonitor.h"
#include "AIPlaysAll/AIPlaysAll_Macro.h"
#include "AIPlaysAll/AIPlaysAll_MacroSeveral.h"
#include "AIPlaysAll/AIPlaysAll_SameButtons.h"
#include "AIPlaysAll/AIPlaysAll_SplatoonPost.h"
#include "AIPlaysAll/AIPlaysAll_SplatoonRaiders.h"
#include "AIPlaysAll/AIPlaysAll_MegaMan.h"
#include "AIPlaysAll/AIPlaysAll_BattleNetwork5.h"
#include "AIPlaysAll/AIPlaysAll_StarForce.h"
#include "AIPlaysAll/AIPlaysAll_AnimalCrossing.h"
#include "AIPlaysAll/AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll/AIPlaysAll_PokemonAgetoCelebi.h"
#include "AIPlaysAll/AIPlaysAll_PokemonDS.h"
#include "AIPlaysAll/AIPlaysAll_PokemonColosseumRng.h"
#include "AIPlaysAll/AIPlaysAll_PokemonColosseumSeed.h"
#include "AIPlaysAll/AIPlaysAll_PokemonColosseumHunt.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreAutoStory.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreDisc.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreMtBattle.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreRoute.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreStory.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreStoryRun.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreStoryTask.h"
#include "AIPlaysAll/AIPlaysAll_PokemonOrreWays.h"
#include "AIPlaysAll/AIPlaysAll_PokemonWishmaker.h"
#include "AIPlaysAll/AIPlaysAll_PokemonWishmakerPrograms.h"
#include "AIPlaysAll/AIPlaysAll_PokemonXdEevee.h"
#include "AIPlaysAll/AIPlaysAll_PokemonXdRng.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"
#include "AIPlaysAll/AIPlaysAll_TasMovie.h"
#include "AIPlaysAll/AIPlaysAll_Tableturf.h"
#include "AIPlaysAll/AIPlaysAll_IslandFinder.h"
#include "AIPlaysAll/AIPlaysAll_MonsterHunter.h"
#include "AIPlaysAll/AIPlaysAll_QuriousCrafting.h"
#include "AIPlaysAll/AIPlaysAll_Forza.h"
#include "AIPlaysAll/AIPlaysAll_InazumaEleven.h"
#include "AIPlaysAll/AIPlaysAll_PaperMario.h"
#include "AIPlaysAll/AIPlaysAll_PokemonSnap.h"
#include "AIPlaysAll/AIPlaysAll_StillPicture.h"
#include "AIPlaysAll/AIPlaysAll_VillagerHunter.h"
#include "AIPlaysAll/AIPlaysAll_VillagerNames.h"
#include "VideoGames/PokemonLGPE/Programs/AutoStory/PokemonLGPE_AutoStory_Tests.h"
#include "VideoGames/PokemonLGPE/Programs/RNG/PokemonLGPE_HiddenItemRNG.h"
#include "VideoGames/PokemonPokopia/Programs/PokemonPokopia_MewStamps.h"
#include "VideoGames/ZeldaTotK/Programs/ZeldaTotK_DragonParts.h"
#include "AIPlaysAll/AIPlaysAll_3DS.h"
#include "AIPlaysAll/AIPlaysAll_3DSChiruno.h"
#include "AIPlaysAll/AIPlaysAll_3DSLink.h"
#include "AIPlaysAll/AIPlaysAll_3DSMemory.h"
#include "AIPlaysAll/AIPlaysAll_3DSPokemon.h"
#include "AIPlaysAll/AIPlaysAll_UsumGame.h"
#include "AIPlaysAll/UsumStory/UsumStory_Tests.h"
#include "AIPlaysAll/AIPlaysAll_Android.h"
#include "AIPlaysAll/AIPlaysAll_AntiCheat.h"
#include "AIPlaysAll/AIPlaysAll_PhonePlay.h"
#include "AIPlaysAll/AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll/AIPlaysAll_PhoneGameWindow.h"
#include "AIPlaysAll/AIPlaysAll_ArknightsAI.h"
#include "AIPlaysAll/AIPlaysAll_ArknightsBattle.h"
#include "AIPlaysAll/AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll/AIPlaysAll_Endfield.h"
#include "AIPlaysAll/AIPlaysAll_AzurLanePlay.h"
#include "AIPlaysAll/FateGrandOrder/FateGrandOrder_Tests.h"
#include "AIPlaysAll/Showdown/Showdown.h"
#include "AIPlaysAll/AIPlaysAll_MoreCheckups.h"
#include "AIPlaysAll/AIPlaysAll_DiscordCleanup.h"
#include "AIPlaysAll/AIPlaysAll_PcAlert.h"
#include "AIPlaysAll/AIPlaysAll_PoolThread.h"
#include "AIPlaysAll/AIPlaysAll_ShortSounds.h"
#include "AIPlaysAll/AIPlaysAll_DiscordLog.h"
#include "AIPlaysAll/AIPlaysAll_OtherWebhooks.h"
#include "AIPlaysAll/AIPlaysAll_Packages.h"
#include "AIPlaysAll/AIPlaysAll_PaMcpServer.h"
#include "AIPlaysAll/AIPlaysAll_SwitchPi.h"
#include "AIPlaysAll/AIPlaysAll_TradeCollection.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "AIPlaysAll/AIPlaysAll_TwitchRaidVote.h"
#include "AIPlaysAll/AIPlaysAll_VirtualPad.h"
#include "AIPlaysAll/AIPlaysAll_VideoMessages.h"
#include "AIPlaysAll/AIPlaysAll_WakeOrRestart.h"
#include "AIPlaysAll/AIPlaysAll_Watch.h"
#include "AIPlaysAll/AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll/AIPlaysAll_WindowVideo.h"
#include "CommonFramework/AudioPipeline/AudioInfo_Tests.h"
#include "CommonFramework/AudioPipeline/Tools/ChannelMixer.h"
#include "CommonFramework/AudioPipeline/SinkPipeline_Tests.h"
#include "CommonFramework/AudioPipeline/IO/AudioFileLoader_Tests.h"
#include "CommonFramework/AudioPipeline/Spectrum/FFTStreamer.h"
#include "CommonFramework/Environment/SystemSleep_Tests.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageStats_Tests.h"
#include "CommonFramework/ImageTypes/ImageRGB32_CustomFree_Tests.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameBufferCache_Tests.h"
#include "CommonFramework/VideoPipeline/UI/VideoOverlayDrawer_Tests.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Recording/StreamHistoryTracker_Tests.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt_Tests.h"
#include "CommonFramework/VideoPipeline/SnapshotManager_Tests.h"
#include "CommonFramework/VideoPipeline/YUVFrameConversion_Tests.h"
#include "CommonTools/StartupChecks/AudioInputCheck.h"
#include "CommonTools/VisualDetectors/BlackBorderDetector.h"
#include "CommonTools/OCR/OCR_Tests.h"
#include "CommonTools/ScreenEvents/ScreenEvents_Tests.h"
#include "Controllers/ControllerSession_Tests.h"
#include "Controllers/JoystickTools_Tests.h"
#include "Controllers/PABotBase2/PABotBase2_DeviceHandle_Tests.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "ML/Models/ML_ModelCache.h"
#if __APPLE__
#include "ML/Models/ML_ONNXModelEditing.h"
#include "ML/Models/ML_ONNXModelParsing.h"
#endif

#include "NintendoSwitch/Inference/NintendoSwitch_CheckOnlineDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_FailedToConnectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdateNeededDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeTileReader.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SelectedButtonDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdatePopupDetector.h"
#include "NintendoSwitch/Programs/NintendoSwitch_FriendRequestDecline.h"
#include "NintendoSwitch/Programs/DateManip/NintendoSwitch2_CheckedDaySkipper.h"
#include "NintendoSwitch/Programs/Typewriter/NintendoSwitch_Typewriter_Tests.h"
#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTrade_Tests.h"
#include "NintendoSwitch/Controllers/SysbotBase/SysbotBase_Connection.h"
#include "PokemonBDSP/PokemonBDSP_Tests.h"

#include "VideoGames/PokemonHome/PokemonHome_Tests.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Tests.h"
#include "VideoGames/PokemonLA/PokemonLA_Tests.h"
#include "VideoGames/PokemonSV/PokemonSV_Tests.h"
#include "VideoGames/PokemonLZA/PokemonLZA_Tests.h"
#include "VideoGames/PokemonChampions/PokemonChampions_Tests.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Tests.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Tests.h"

#include "ComputerPrograms_UnitTestRunner.h"

namespace PokemonAutomation{
namespace ComputerPrograms{






UnitTestDatabase make_UNIT_TESTS_ALL(){
    UnitTestDatabase ret;

    add_tests_QtEventThreadPool(ret, GlobalThreadPools::computation_normal());
    add_tests_Sockets(ret, GlobalThreadPools::unlimited_normal());
    add_tests_ServerSocket(ret, GlobalThreadPools::unlimited_normal());
    add_tests_HttpServer(ret, GlobalThreadPools::unlimited_normal());
    add_tests_McpServer(ret, GlobalThreadPools::unlimited_normal());
    add_tests_BlackBorderDetector(ret);
    add_tests_AudioInputCheck(ret);
    add_tests_ExpressionEvaluator(ret);
    add_tests_ListenerSet(ret);
    add_tests_JsonTools(ret);
    add_tests_MoveOnlyFunction(ret);
    add_tests_PeriodicRunner(ret);
    add_tests_VirtualClock(ret);
    add_tests_MemoryPool(ret);
    SysbotBase::add_tests_SysbotBasePing(ret);
    SysbotBase::add_tests_SysbotBaseReceiveLine(ret);
    SysbotBase::add_tests_SysbotBaseShutdown(ret);
    MgbaLink::add_tests(ret);
    MgbaLink::add_key_tests(ret);
    MgbaLink::add_key_sender_tests(ret);
    NintendoSwitch::add_tests_MgbaLinkKeyMap(ret);
    add_tests_VideoSource_MgbaLink(ret);
    add_tests_AudioInfo(ret);
    add_tests_ChannelMixerMatrix(ret);
    add_tests_FFTStreamer(ret);
    add_tests_SinkPipeline(ret);
    add_tests_AudioFileLoader(ret);
    add_tests_ImageStats(ret);
    add_tests_ImageRGB32_CustomFree(ret);
    add_tests_VideoFrameBufferCache(ret);
    add_tests_VideoOverlayDrawer(ret);
    add_tests_YUVFrameConversion(ret);
    add_tests_VideoFrameQt(ret);
    add_tests_SnapshotManager(ret);
    add_tests_StreamHistoryTracker(ret);
    add_tests_SystemSleep(ret);
    add_tests_ControllerSession(ret);
    PABotBase2::add_tests_DeviceHandle(ret);
    add_tests_JoystickTools(ret);
    ML::add_tests_ModelCache(ret);
#if __APPLE__
    //  Only macOS uses it, to work around CoreML.
    ML::add_tests_ONNXModelParsing(ret);
    ML::add_tests_ONNXModelEditing(ret);
#endif
    ML::add_tests_PaddleOCRPipeline(ret);
    OCR::add_tests(ret);
    Kernels::add_tests(ret);
    Pokemon::add_tests_Navigation(ret);
    Pokemon::TradeGuide::add_tests(ret);
    Pokemon::add_tests_AutoStory(ret);
    Pokemon::TradePlanner::add_tests(ret);
    AIPlaysAll::TradeCollection::add_tests(ret);
    add_tests_ScreenEvents(ret);
    AIPlaysAll::ClaudePlays::BattleBrain::add_tests_BattleBrain(ret);
    AIPlaysAll::ClaudePlays::add_tests_Challenge(ret);
    AIPlaysAll::ClaudePlays::add_tests_DualScreen(ret);
    AIPlaysAll::ClaudePlays::add_tests_Orders(ret);
    AIPlaysAll::ClaudePlays::add_tests_GoldSilverCrystal(ret);
    AIPlaysAll::add_tests_WindowTouch(ret);
    AIPlaysAll::add_tests_Speaker(ret);
    AIPlaysAll::ClaudePlays::add_tests_EasyStart(ret);
    AIPlaysAll::ClaudePlays::add_tests_Emulator(ret);
    AIPlaysAll::ClaudePlays::add_tests_Engine(ret);
    AIPlaysAll::ClaudePlays::add_tests_Expert(ret);
    AIPlaysAll::ClaudePlays::add_tests_GameRules(ret);
    AIPlaysAll::ClaudePlays::add_tests_ScarletViolet(ret);
    AIPlaysAll::ClaudePlays::add_tests_SwordShield(ret);
    AIPlaysAll::ClaudePlays::add_tests_BrilliantDiamond(ret);
    AIPlaysAll::ClaudePlays::add_tests_LegendsArceus(ret);
    AIPlaysAll::ClaudePlays::add_tests_LegendsZA(ret);
    AIPlaysAll::ClaudePlays::add_tests_RubySapphireEmerald(ret);
    AIPlaysAll::ClaudePlays::add_tests_ScreenExperts(ret);
    AIPlaysAll::ClaudePlays::add_tests_TilePath(ret);
    AIPlaysAll::ClaudePlays::add_tests_LinksAwakening(ret);
    AIPlaysAll::ClaudePlays::add_tests_MarioLand(ret);
    AIPlaysAll::ClaudePlays::add_tests_Metroid2(ret);
    AIPlaysAll::ClaudePlays::add_tests_RedBlueYellow(ret);
    AIPlaysAll::ClaudePlays::add_tests_TradingCardGame(ret);
    AIPlaysAll::ClaudePlays::add_tests_Rounds(ret);
    AIPlaysAll::ClaudePlays::add_tests_Sees(ret);
    AIPlaysAll::ClaudePlays::add_tests_ClaudePlaysTrials(ret);
    AIPlaysAll::add_tests_Macro(ret);
    AIPlaysAll::FrlgMemory::add_tests_FrlgMemory(ret);
    AIPlaysAll::Gen2Memory::add_tests_Gen2Memory(ret);
    AIPlaysAll::add_tests_Gen2Shiny(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryEmulator(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryMemory(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryMenus(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryBattle(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryRunner(ret);
    AIPlaysAll::DsStory::add_tests_DsStoryProgram(ret);
    AIPlaysAll::GameBoyStory::add_tests_GameBoyStory(ret);
    AIPlaysAll::add_tests_Gen3Wild(ret);
    AIPlaysAll::Collection::add_tests(ret);
    AIPlaysAll::Collection::add_tests_CollectionData(ret);
    AIPlaysAll::Collection::add_tests_CollectionImport(ret);
    AIPlaysAll::Collection::add_tests_CollectionWays(ret);
    AIPlaysAll::add_tests_HuntLog(ret);
    AIPlaysAll::add_tests_SaveBackup(ret);
    AIPlaysAll::SwitchSaves::add_tests(ret);
    AIPlaysAll::add_tests_HuntPace(ret);
    AIPlaysAll::TimeLeft::add_tests_TimeLeft(ret);
    AIPlaysAll::add_tests_ShinyFilter(ret);
    AIPlaysAll::add_tests_HuntOverview(ret);
    AIPlaysAll::add_tests_MgbaBuiltIn(ret);
    AIPlaysAll::add_tests_StoryRun(ret);
    AIPlaysAll::LegendsArceus::add_tests_LASeedFinder(ret);
    AIPlaysAll::SwitchBoxes::add_tests_SwitchBoxes(ret);
    AIPlaysAll::add_tests_ButtonWatch(ret);
    AIPlaysAll::add_tests_ErrorHelp(ret);
    AIPlaysAll::add_tests_GraphicsWatch(ret);
    AIPlaysAll::add_tests_WiredFallback(ret);
    AIPlaysAll::add_tests_LetGo(ret);
    AIPlaysAll::add_tests_Favorites(ret);
    AIPlaysAll::add_tests_SameButtons(ret);
    AIPlaysAll::add_tests_MacroSeveral(ret);
    AIPlaysAll::add_tests_Packages(ret);
    AIPlaysAll::add_tests_PaMcpServer(ret);
    AIPlaysAll::add_tests_Switch2Wireless(ret);
    AIPlaysAll::add_tests_SwitchWake(ret);
    AIPlaysAll::SwShRng::add_tests_SwShRngMonitor(ret);
    AIPlaysAll::add_tests_SplatoonPost(ret);
    AIPlaysAll::add_tests_SplatoonRaiders(ret);
    AIPlaysAll::add_tests_MegaMan(ret);
    AIPlaysAll::add_tests_BattleNetwork5(ret);
    AIPlaysAll::add_tests_StarForce(ret);
    AIPlaysAll::add_tests_AnimalCrossing(ret);
    AIPlaysAll::add_tests_DragonQuestMonsters(ret);
    AIPlaysAll::add_tests_PokemonAgetoCelebi(ret);
    AIPlaysAll::PokemonDS::add_tests_PokemonDS(ret);
    AIPlaysAll::add_tests_PokemonColosseumRng(ret);
    AIPlaysAll::add_tests_PokemonColosseumSeed(ret);
    AIPlaysAll::add_tests_PokemonOrreScreen(ret);
    AIPlaysAll::add_tests_PokemonWishmaker(ret);
    AIPlaysAll::add_tests_PokemonWishmakerPrograms(ret);
    AIPlaysAll::add_tests_PokemonOrreMenu(ret);
    AIPlaysAll::add_tests_PokemonOrreMtBattle(ret);
    AIPlaysAll::add_tests_PokemonOrreAutoStory(ret);
    AIPlaysAll::add_tests_PokemonOrreDisc(ret);
    AIPlaysAll::add_tests_PokemonOrreRoute(ret);
    AIPlaysAll::add_tests_PokemonOrreStory(ret);
    AIPlaysAll::add_tests_PokemonOrreStoryRun(ret);
    AIPlaysAll::add_tests_PokemonOrreStoryTask(ret);
    AIPlaysAll::add_tests_PokemonOrreWays(ret);
    AIPlaysAll::add_tests_PokemonColosseumHunt(ret);
    AIPlaysAll::add_tests_PokemonXdEevee(ret);
    AIPlaysAll::add_tests_PokemonXdRng(ret);
    AIPlaysAll::add_tests_ResetPictures(ret);
    AIPlaysAll::add_tests_TasMovie(ret);
    AIPlaysAll::add_tests_Tableturf(ret);
    AIPlaysAll::add_tests_IslandFinder(ret);
    AIPlaysAll::add_tests_VillagerNames(ret);
    AIPlaysAll::add_tests_VillagerHunter(ret);
    NintendoSwitch::PokemonPokopia::add_tests_PokopiaMewStamps(ret);
    AIPlaysAll::add_tests_QuriousCrafting(ret);
    AIPlaysAll::add_tests_MonsterHunter(ret);
    AIPlaysAll::add_tests_Forza(ret);
    AIPlaysAll::add_tests_InazumaEleven(ret);
    AIPlaysAll::add_tests_StillPicture(ret);
    AIPlaysAll::add_tests_PokemonSnap(ret);
    AIPlaysAll::add_tests_PaperMario(ret);
    NintendoSwitch::ZeldaTotK::add_tests_DragonParts(ret);
    NintendoSwitch::PokemonLGPE::add_tests_AutoStory(ret);
    NintendoSwitch::PokemonLGPE::add_tests_HiddenItemRNG(ret);
    AIPlaysAll::ThreeDS::add_tests_ThreeDS(ret);
    AIPlaysAll::ThreeDS::add_tests_ThreeDSLink(ret);
    AIPlaysAll::ThreeDS::add_tests_ThreeDSChiruno(ret);
    AIPlaysAll::ThreeDS::add_tests_ThreeDSPokemon(ret);
    AIPlaysAll::ThreeDS::add_tests_ThreeDSMemory(ret);
    AIPlaysAll::UsumRng::add_tests_UsumGame(ret);
    AIPlaysAll::UsumStory::add_tests_UsumStory(ret);
    AIPlaysAll::Android::add_tests_Android(ret);
    AIPlaysAll::add_tests_AntiCheat(ret);
    AIPlaysAll::Android::add_tests_PhonePlay(ret);
    AIPlaysAll::PhoneGame::add_tests_PhoneGame(ret);
    AIPlaysAll::PhoneGame::add_tests_PhoneGameWindow(ret);
    AIPlaysAll::Arknights::add_tests_Arknights(ret);
    AIPlaysAll::Arknights::add_tests_ArknightsAI(ret);
    AIPlaysAll::Arknights::add_tests_ArknightsBattle(ret);
    AIPlaysAll::Endfield::add_tests_Endfield(ret);
    AIPlaysAll::AzurLane::add_tests_AzurLane(ret);
    AIPlaysAll::FateGrandOrder::add_tests_FateGrandOrder(ret);
    AIPlaysAll::Showdown::add_tests_Showdown(ret);
    AIPlaysAll::add_tests_MoreCheckups(ret);
    AIPlaysAll::OtherWebhooks::add_tests_OtherWebhooks(ret);
    AIPlaysAll::DiscordCleanup::add_tests_DiscordCleanup(ret);
    AIPlaysAll::add_tests_PcAlert(ret);
    AIPlaysAll::add_tests_PoolThread(ret);
    AIPlaysAll::add_tests_ShortSounds(ret);
    AIPlaysAll::DiscordLog::add_tests_DiscordLog(ret);
    AIPlaysAll::add_tests_SwitchPi(ret);
    AIPlaysAll::Twitch::add_tests_Twitch(ret);
    AIPlaysAll::Twitch::add_tests_TwitchRaidVote(ret);
    AIPlaysAll::add_tests_VirtualPad(ret);
    AIPlaysAll::add_tests_VideoMessages(ret);
    AIPlaysAll::add_tests_WakeOrRestart(ret);
    AIPlaysAll::add_tests_Watch(ret);
    AIPlaysAll::add_tests_WindowPicture(ret);
    AIPlaysAll::add_tests_WindowVideo(ret);
    AIPlaysAll::add_tests_FrameReplay(ret);
    AIPlaysAll::add_tests_TesterPictures(ret);
    NintendoSwitch::add_tests_CheckOnlineDetector(ret);
    NintendoSwitch::add_tests_FailedToConnectDetector(ret);
    NintendoSwitch::add_tests_UpdateNeededDetector(ret);
    NintendoSwitch::add_tests_SystemKeyboardDetector(ret);
    NintendoSwitch::add_tests_HomeMenuDetector(ret);
    NintendoSwitch::add_tests_HomeTileReader(ret);
    NintendoSwitch::add_tests_LinkTrade(ret);
    NintendoSwitch::add_tests_UpdatePopupDetector(ret);
    NintendoSwitch::add_tests_SelectedButtonDetector(ret);
    NintendoSwitch::FriendRequests::add_tests(ret);
    NintendoSwitch::DateSkippers::Switch2::add_tests_CheckedDaySkipper(ret);
    NintendoSwitch::Typewriter::add_tests_TypewriterTextMapping(ret);
    NintendoSwitch::PokemonBDSP::add_tests(ret);
    NintendoSwitch::PokemonFRLG::add_tests(ret);
    NintendoSwitch::PokemonRSE::add_tests(ret);
    NintendoSwitch::PokemonHome::add_tests(ret);
    NintendoSwitch::PokemonSwSh::add_tests(ret);
    NintendoSwitch::PokemonLA::add_tests(ret);
    NintendoSwitch::PokemonSV::add_tests(ret);
    NintendoSwitch::PokemonLZA::add_tests(ret);
    NintendoSwitch::PokemonChampions::add_tests(ret);

    return ret;
}




const UnitTestDatabase& UNIT_TESTS_ALL(){
    static UnitTestDatabase database = make_UNIT_TESTS_ALL();
    return database;
}
StringSelectDatabase make_TEST_DATABASE(){
    StringSelectDatabase database;
    for (auto& test : UNIT_TESTS_ALL()){
        database.add_entry(StringSelectEntry(test.first, test.first));
    }
    return database;
}
const std::shared_ptr<const StringSelectDatabase>& TEST_DATABASE(){
    static const std::shared_ptr<const StringSelectDatabase> database =
        std::make_shared<StringSelectDatabase>(make_TEST_DATABASE());
    return database;
}


namespace{

//  For each test in `UNIT_TESTS_ALL()` whose name contains `filter`, in name order, call
//  `add_test(test)`. An empty `filter` matches all the tests. Return the number of tests
//  visited.
template <class AddTest>
size_t add_tests_matching(const std::string& filter, AddTest&& add_test){
    size_t count = 0;
    for (const auto& test : UNIT_TESTS_ALL()){
        if (filter.empty() || test.first.contains(filter)){
            count++;
            add_test(test.second);
        }
    }
    return count;
}


void enable_and_log_test_image_distortions(Logger& logger){
    enable_test_image_distortions(UNIT_TEST_RESOURCE_PATH(), AIPlaysAll::more_test_image_labels());
    const TestImageDistortionManager& manager = *test_image_distortion_manager();
    std::string labels;
    for (size_t c = 0; c < manager.num_test_distortions(); c++){
        labels += c == 0 ? "" : ", ";
        labels += manager.test_distortion_label(c);
    }
    logger.log("Color distortion augmentation enabled. Image tests with labeled images also run with: " + labels);
}

size_t MAX_NUM_TESTS_TO_SHOWN = 1000;

}



UnitTestRunner_Descriptor::UnitTestRunner_Descriptor()
    : ComputerProgramDescriptor(
        "UnitTestRunner",
        "Nintendo Switch",
        "Unit Test Runner",
        "",
        "UI to run unit tests.",
        PanelQualityStanding::DEVELOPER
    )
{}
class UnitTestRunner_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : tests(m_stats["Tests"])
        , passed(m_stats["Passed"])
        , failed(m_stats["Failed"])
        , skipped(m_stats["Skipped"])
        , oom(m_stats["OOM"])
    {
        m_display_order.emplace_back("Tests");
        m_display_order.emplace_back("Passed");
        m_display_order.emplace_back("Failed");
        m_display_order.emplace_back("Skipped");
        m_display_order.emplace_back("OOM");
    }

    std::atomic<uint64_t>& tests;
    std::atomic<uint64_t>& passed;
    std::atomic<uint64_t>& failed;
    std::atomic<uint64_t>& skipped;
    std::atomic<uint64_t>& oom;
};
std::unique_ptr<StatsTracker> UnitTestRunner_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}





UnitTestRunner::~UnitTestRunner(){
    SUBSTRING_TEST.remove_listener(*this);
    RUN_MODE.remove_listener(*this);
}
UnitTestRunner::UnitTestRunner()
    : RESOURCE_LABEL("<b>Test Resources Path:</b>")
    , RESOURCE_PATH(
        false,
        LockMode::READ_ONLY,
        UNIT_TEST_RESOURCE_PATH(),
        ""
    )
    , RUN_MODE(
        "<b>Run Mode:</b>",
        {
            {RunMode::RUN_ONE,              "run-one",              "Run One Test"},
            {RunMode::RUN_SUBSTRING_MATCH,  "run-substring-match",  "Run Matching Substrings"},
            {RunMode::RUN_ALL,              "run-all",              "Run All Tests"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        RunMode::RUN_SUBSTRING_MATCH
    )
    , SINGLE_TEST_LABEL("<b>Test Name:</b>")
    , SINGLE_TEST(
        TEST_DATABASE(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , SUBSTRING_TEST_LABEL("<b>Run All Tests Containing This Substring:</b>")
    , SUBSTRING_TEST(false, LockMode::LOCK_WHILE_RUNNING, "", "PokemonSwSh")
    , USE_IMAGE_DISTORTION_AUGMENTATIONS(
        "<b>Also Run With Image Distortion Augmentations:</b><br>"
        "Each image test will also be run with additional image distortion augmentations to simulate "
        "different capture card distortions.<br>"
        "Only images with a recorded distortion label are used to augment the tests.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , TESTS_TO_RUN(
        "<b>Tests to Run:</b>",
        LockMode::READ_ONLY,
        "", ""
    )
    , PASSED_TESTS(
        "<b>Passing Tests:</b>",
        LockMode::READ_ONLY,
        "", ""
    )
    , FAILED_TESTS(
        "<b>Failing Tests:</b>",
        LockMode::READ_ONLY,
        "", ""
    )
{
    PA_ADD_STATIC(RESOURCE_LABEL);
    PA_ADD_STATIC(RESOURCE_PATH);
    PA_ADD_OPTION(RUN_MODE);
    PA_ADD_STATIC(SINGLE_TEST_LABEL);
    PA_ADD_OPTION(SINGLE_TEST);
    PA_ADD_STATIC(SUBSTRING_TEST_LABEL);
    PA_ADD_OPTION(SUBSTRING_TEST);
    PA_ADD_OPTION(USE_IMAGE_DISTORTION_AUGMENTATIONS);
    PA_ADD_STATIC(TESTS_TO_RUN);
    PA_ADD_OPTION(PASSED_TESTS);
    PA_ADD_OPTION(FAILED_TESTS);

    UnitTestRunner::on_config_value_changed(this);

    RUN_MODE.add_listener(*this);
    SUBSTRING_TEST.add_listener(*this);
}
void UnitTestRunner::on_config_value_changed(void* object){
    if (object == &RUN_MODE){
        SINGLE_TEST_LABEL.set_visibility(ConfigOptionState::HIDDEN);
        SINGLE_TEST.set_visibility(ConfigOptionState::HIDDEN);
        SUBSTRING_TEST_LABEL.set_visibility(ConfigOptionState::HIDDEN);
        SUBSTRING_TEST.set_visibility(ConfigOptionState::HIDDEN);
        TESTS_TO_RUN.set_visibility(ConfigOptionState::HIDDEN);

        switch ((RunMode)RUN_MODE){
        case RunMode::RUN_ONE:
            SINGLE_TEST_LABEL.set_visibility(ConfigOptionState::ENABLED);
            SINGLE_TEST.set_visibility(ConfigOptionState::ENABLED);
            break;
        case RunMode::RUN_SUBSTRING_MATCH:
            SUBSTRING_TEST_LABEL.set_visibility(ConfigOptionState::ENABLED);
            SUBSTRING_TEST.set_visibility(ConfigOptionState::ENABLED);
            TESTS_TO_RUN.set_visibility(ConfigOptionState::ENABLED);
            break;
        case RunMode::RUN_ALL:
            break;
        }
        return;
    }
    if (object == &SUBSTRING_TEST){
        std::string name = SUBSTRING_TEST;
        TESTS_TO_RUN.set("");
        size_t num_shown = 0;
        size_t count = add_tests_matching(name, [&](std::shared_ptr<const UnitTest> test){
            if (++num_shown <= MAX_NUM_TESTS_TO_SHOWN){
                TESTS_TO_RUN.append(test->name() + "\n");
            }
        });
        if (count > MAX_NUM_TESTS_TO_SHOWN){
            TESTS_TO_RUN.append("<" + tostr_u_commas(count - MAX_NUM_TESTS_TO_SHOWN) + " more...>\n");
        }
        TESTS_TO_RUN.set_label("<b>Tests to Run: " + tostr_u_commas(count) + "</b>");
    }
}


void UnitTestRunner::program(ProgramEnvironment& env, CancellableScope& scope){
    m_total_failed.store(0, std::memory_order_release);
    PASSED_TESTS.set("");
    FAILED_TESTS.set("");

    m_env = &env;
    ScopeExit run_on_exit([this]{
        m_env = nullptr;
    });

    if (USE_IMAGE_DISTORTION_AUGMENTATIONS){
        try{
            enable_and_log_test_image_distortions(env.logger());
        }catch (Exception& e){
            throw UserSetupError(env.logger(), "Unable to load image distortion data: " + e.to_str());
        }
    }else{
        disable_test_image_distortions();
    }

    //  Uncapped pool: the runner caps the # of concurrently running tests itself, and
    //  dispatch_now_blocking() would stall the dispatcher once a capped pool saturates.
    PokemonAutomation::UnitTestRunner runner(
        &scope,
        env.logger(),
        GlobalThreadPools::unlimited_normal()
    );
    runner.add_listener(*this);


    const UnitTestDatabase& all_tests = UNIT_TESTS_ALL();

    auto add_matching = [&](const std::string& filter){
        add_tests_matching(filter, [&](std::shared_ptr<const UnitTest> test){
            runner.add_test(test);
        });
    };

    switch ((RunMode)RUN_MODE){
    case RunMode::RUN_ONE:{
        auto iter = all_tests.find(SINGLE_TEST.slug());
        if (iter == all_tests.end()){
            throw InternalProgramError(
                &env.logger(),
                PA_CURRENT_FUNCTION,
                "Test does not exist: " + SINGLE_TEST.display_name()
            );
        }
        runner.add_test(iter->second);
        break;
    }
    case RunMode::RUN_SUBSTRING_MATCH:
        add_matching(SUBSTRING_TEST);
        break;
    case RunMode::RUN_ALL:
        add_matching("");
        break;
    }

    runner.run();

    if (m_total_failed.load(std::memory_order_acquire) > 0 && USE_IMAGE_DISTORTION_AUGMENTATIONS){
        FAILED_TESTS.append("See " + UNIT_TEST_DEBUG_PATH() + " for any augmented images that failed the tests.");
    }
}



void UnitTestRunner::on_test_finished(
    std::shared_ptr<const UnitTest> test,
    UnitTestResult result
){
    if (m_env == nullptr){
        return;
    }
    UnitTestRunner_Descriptor::Stats& stats = m_env->current_stats<UnitTestRunner_Descriptor::Stats>();
    stats.tests++;
    switch (result.result){
    case UnitTestResult::PASSED:{
        uint64_t passed = stats.passed.fetch_add(1) + 1;
        if (passed <= MAX_NUM_TESTS_TO_SHOWN){
            PASSED_TESTS.append(test->name() + "\n");
        }else if (passed == MAX_NUM_TESTS_TO_SHOWN + 1){
            PASSED_TESTS.append("<more not shown...>\n");
        }
        break;
    }
    case UnitTestResult::FAILED:{
        uint64_t failed = m_total_failed.fetch_add(1) + 1;
        stats.failed++;
        if (failed <= MAX_NUM_TESTS_TO_SHOWN){
            FAILED_TESTS.append("FAILED: " +  test->name() + ": " + result.message + "\n");
        }else if (failed == MAX_NUM_TESTS_TO_SHOWN + 1){
            FAILED_TESTS.append("<more not shown...>\n");
        }
        break;
    }
    case UnitTestResult::SKIPPED:
        stats.skipped++;
        break;
    case UnitTestResult::OOM:{
        uint64_t failed = m_total_failed.fetch_add(1) + 1;
        stats.oom++;
        if (failed <= MAX_NUM_TESTS_TO_SHOWN){
            FAILED_TESTS.append("OOM: " + test->name() + "\n");
        }else if (failed == MAX_NUM_TESTS_TO_SHOWN + 1){
            FAILED_TESTS.append("<more not shown...>\n");
        }
        break;
    }
    }
    m_env->update_stats();
}






bool CommandLineUnitTestRunner::run(bool augment_color_distortions, const std::string& test_substring){
    if (augment_color_distortions){
        //  Turn on the distortion runs before any test runs. Each `ImageUnitTest` checks the
        //  global manager when it runs, and only runs with distortions if it is on.
        try{
            enable_and_log_test_image_distortions(m_logger);
        }catch (Exception& e){
            m_logger.log("Unable to load the test image distortions: " + e.to_str(), COLOR_RED);
            return true;
        }
    }

    //  Uncapped pool: the runner caps the # of concurrently running tests itself, and
    //  dispatch_now_blocking() would stall the dispatcher once a capped pool saturates.
    PokemonAutomation::UnitTestRunner runner(
        m_logger,
        GlobalThreadPools::unlimited_normal()
    );
    runner.add_listener(*this);
    size_t num_matching = add_tests_matching(test_substring, [&](std::shared_ptr<const UnitTest> test){
        runner.add_test(test);
    });
    if (!test_substring.empty()){
        if (num_matching == 0){
            m_logger.log("No test name contains \"" + test_substring + "\". No tests will be run.", COLOR_ORANGE);
        }else{
            m_logger.log("Running the " + tostr_u_commas(num_matching) + " tests whose name contains \"" + test_substring + "\"");
        }
    }
    runner.run();

    const bool any_failed = m_failed_tests.load(std::memory_order_acquire) > 0;
    //  At Error when a test failed, so `--log-level error` still prints this summary.
    m_logger.log(
        "Tests Finished:"
        "\n    Passed:  " + tostr_u_commas(m_passed_tests.load(std::memory_order_acquire)) +
        "\n    Failed:  " + tostr_u_commas(m_failed_tests.load(std::memory_order_acquire)) +
        "\n    Skipped: " + tostr_u_commas(m_skipped_tests.load(std::memory_order_acquire)),
        any_failed ? LogLevel::Error : LogLevel::Info
    );
    return any_failed;
}
void CommandLineUnitTestRunner::on_test_finished(
    std::shared_ptr<const UnitTest>,
    UnitTestResult result
){
    //  Only count the results here: `PokemonAutomation::UnitTestRunner` already logs each one.
    switch (result.result){
    case UnitTestResult::SKIPPED:
        m_skipped_tests++;
        break;
    case UnitTestResult::PASSED:
        m_passed_tests++;
        break;
    case UnitTestResult::FAILED:
    case UnitTestResult::OOM:
        m_failed_tests++;
        break;
    }
}











}
}

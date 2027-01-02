/*  FRLG Story Generator: the overworld of the Hoenn games, its specials
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C functions the scripts call (data/specials.inc) as far as they change
 *  something here, and the trainer battles (src/battle_setup.c). pokeruby has
 *  many of them under another name (ruby_names()), and a few of its own.
 *
 */

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include "EmeraldWorld.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

constexpr int IMPASSABLE = 0xC00;           //  MAPGRID_IMPASSABLE
constexpr int METATILE_ROW_WIDTH = 8;       //  include/global.fieldmap.h

//  Specials that only show, sound, wait, or fill a text; and those that keep
//  books this world does not have (TV shows, records, link play).
const std::set<std::string>& quiet_specials(){
    static const std::set<std::string> LIST = {
        "BufferContestTrainerAndMonNames", "BufferContestWinnerMonName", "BufferContestWinnerTrainerName", "BufferDeepLinkPhrase",
        "BufferMonNickname", "BufferTrendyPhraseString", "BufferUnionRoomPlayerName", "CableClubSaveGame", "CleanupLinkRoomState",
        "ClearQuizLadyPlayerAnswer", "CloseDeptStoreElevatorWindow", "CloseLink", "CopyCurSecretBaseOwnerName_StrVar1", "DoPCTurnOffEffect",
        "DoPCTurnOnEffect", "DoPokeNews", "DoTVShow", "DoTVShowInSearchOfTrainers", "DoWateringBerryTreeAnim", "DrawWholeMapView",
        "ExitLinkRoom", "FinishCyclingRoadChallenge", "GabbyAndTyAfterInterview", "GabbyAndTyBeforeInterview", "GenerateGiddyLine",
        "GetContestLadyMonSpecies", "GetDaycareMonNicknames", "GetLinkPartnerNames", "GetMartEmployeeObjectEventId",
        "GetMomOrDadStringForTVMessage", "GetPlayerBigGuyGirlString", "GetRivalSonDaughterString", "GetSecretBaseNearbyMapName",
        "GetTraderTradedFlag", "HideContestEntryMonPic", "IncrementDailyPickedBerries", "IncrementDailyPlantedBerries", "InitRoamer",
        "InitSecretBaseDecorationSprites", "InitSecretBaseVars", "InitUnionRoom", "InterviewAfter", "InterviewBefore", "LoadPlayerBag",
        "MoveOutOfSecretBase", "MoveOutOfSecretBaseFromOutside", "ObjectEventInteractionGetBerryCountString",
        "ObjectEventInteractionGetBerryName", "ObjectEventInteractionPlantBerryTree", "ObjectEventInteractionRemoveBerryTree",
        "ObjectEventInteractionWaterBerryTree", "PlayBardSong", "PlayTrainerEncounterMusic", "PlayerFaceTrainerAfterBattle",
        "PrintPlayerBerryPowderAmount", "PutLilycoveContestLadyShowOnTheAir", "RemoveRecordsWindow", "ResetTVShowState",
        "ResetTrickHouseNuggetFlag", "RotatingGate_InitPuzzle", "RotatingGate_InitPuzzleAndGraphics", "SaveBardSongLyrics",
        "Script_ClearHeldMovement", "Script_FadeOutMapMusic", "Script_ResetUnionRoomTrade", "Script_StorytellerDisplayStory",
        "Script_StorytellerInitializeRandomStat", "SetCableClubWarp", "SetContestCategoryStringVarForInterview", "SetDeptStoreFloor",
        "SetHipsterTaughtWord", "SetMatchCallRegisteredFlag", "SetMauvilleOldManObjEventGfx", "SetTrickHouseNuggetFlag",
        "SetUnlockedPokedexFlags", "ShakeCamera", "ShowContestEntryMonPic", "ShowEasyChatProfile", "ShowFieldMessageStringVar4",
        "ShowPokedexRatingMessage", "SpawnLinkPartnerObjectEvent", "Special_BeginCyclingRoadChallenge", "StartMirageTowerDisintegration",
        "StartMirageTowerFossilFallAndSink", "StartMirageTowerShake", "StartPlayerDescendMirageTower", "StorytellerUpdateStat",
        "TryPutNameRaterShowOnTheAir", "TryPutTreasureInvestigatorsOnAir", "TurnOffTVScreen", "TurnOnTVScreen", "UpdateCyclingRoadState",
    };
    return LIST;
}
//  Specials that ask something about what this world does not keep; the answer
//  is no, none, 0, as for a new player.
const std::set<std::string>& no_specials(){
    static const std::set<std::string> LIST = {
        "CheckDaycareMonReceivedMail", "CheckForPlayersHouseNews", "CheckInteractedWithFriendsPosterDecor", "CheckLeadMonBeauty",
        "CheckLeadMonCool", "CheckLeadMonCute", "CheckLeadMonSmart", "CheckLeadMonTough", "CheckPlayerHasSecretBase",
        "CountPlayerTrainerStars", "DoesPartyHaveEnigmaBerry", "FoundBlackGlasses", "GabbyAndTyGetBattleNum", "GabbyAndTyGetLastBattleTrivia",
        "GabbyAndTyGetLastQuote", "GetContestPlayerId", "GetContestWinnerId", "GetDaycareState", "GetDewfordHallPaintingNameIndex",
        "GetFirstFreePokeblockSlot", "GetGabbyAndTyLocalIds", "GetLeadMonFriendshipScore", "GetMysteryGiftCardStat",
        "GetNextActiveShowIfMassOutbreak", "GetRandomActiveShowIdx", "GetRecordedCyclingRoadResults", "GetSelectedTVShow", "GetSlotMachineId",
        "GetWeekCount", "GiddyShouldTellAnotherTale", "HasAllHoennMons", "HasBardSongBeenChanged", "HasEnoughBerryPowder",
        "HasHipsterTaughtWord", "HasMonWonThisContestBefore", "HasStorytellerAlreadyRecorded", "IsBadEggInParty", "IsContestWithRSPlayer",
        "IsDodrioInParty", "IsEnigmaBerryValid", "IsGabbyAndTyShowOnTheAir", "IsLeadMonNicknamedOrNotEnglish", "IsMonOTIDNotPlayers",
        "IsPokemonJumpSpeciesInParty", "IsPokerusInParty", "IsSelectedMonEgg", "IsTrainerReadyForRematch", "IsTrainerRegistered",
        "IsTrendyPhraseBoring", "IsWirelessAdapterConnected", "IsWirelessContest", "LeadMonHasEffortRibbon", "MonOTNameNotPlayer",
        "ObjectEventInteractionGetBerryTreeData", "PlayerNotAtTrainerHillEntrance", "ScriptGetPokedexInfo", "Script_GetCurrentMauvilleMan",
        "ShouldDistributeEonTicket", "ShouldShowBoxWasFullMessage", "ShouldTryRematchBattle", "Special_AreLeadMonEVsMaxedOut",
        "StorytellerGetFreeStorySlot", "ValidateEReaderTrainer", "ValidateSavedWonderCard",
    };
    return LIST;
}

//  pokeruby's names of functions Emerald has too, with the same effect here.
const std::unordered_map<std::string, std::string>& ruby_names(){
    static const std::unordered_map<std::string, std::string> MAP = {
        {"ScrSpecial_HealPlayerParty", "HealPlayerParty"}, {"ScrSpecial_ChooseStarter", "ChooseStarter"},
        {"ScrSpecial_StartWallyTutorialBattle", "StartWallyTutorialBattle"}, {"PutZigzagoonInPlayerParty", "LoadWallyZigzagoon"},
        {"EndTrainerApproach", "DoTrainerApproach"}, {"ScrSpecial_ShowTrainerNonBattlingSpeech", "ShowTrainerCantBattleSpeech"},
        {"SetUpTrainerMovement", "SetTrainerFacingDirection"}, {"ScrSpecial_GetTrainerBattleMode", "GetTrainerBattleMode"},
        {"MauvilleGymSpecial1", "MauvilleGymPressSwitch"}, {"MauvilleGymSpecial2", "MauvilleGymSetDefaultBarriers"},
        {"MauvilleGymSpecial3", "MauvilleGymDeactivatePuzzle"}, {"PetalburgGymSlideOpenDoors", "PetalburgGymSlideOpenRoomDoors"},
        {"PetalburgGymOpenDoorsInstantly", "PetalburgGymUnlockRoomDoors"}, {"ScrSpecial_RockSmashWildEncounter", "RockSmashWildEncounter"},
        {"CountAlivePartyMonsExceptSelectedOne", "CountPartyAliveNonEggMons_IgnoreVar0x8004Slot"},
        {"SelectMoveTutorMon", "ChooseMonForMoveRelearner"}, {"SelectMonForNPCTrade", "ChoosePartyMon"},
        {"sp0C8_whiteout_maybe", "SetCB2WhiteOut"}, {"ScrSpecial_GetCurrentMauvilleMan", "Script_GetCurrentMauvilleMan"},
        {"ScrSpecial_GenerateGiddyLine", "GenerateGiddyLine"}, {"ScrSpecial_GiddyShouldTellAnotherTale", "GiddyShouldTellAnotherTale"},
        {"ScrSpecial_HasBardSongBeenChanged", "HasBardSongBeenChanged"}, {"ScrSpecial_PlayBardSong", "PlayBardSong"},
        {"ScrSpecial_GetHipsterSpokenFlag", "HasHipsterTaughtWord"}, {"ScrSpecial_SetHipsterSpokenFlag", "SetHipsterTaughtWord"},
        {"ScrSpecial_GetTraderTradedFlag", "GetTraderTradedFlag"}, {"LeadMonNicknamed", "IsLeadMonNicknamedOrNotEnglish"},
        {"DaycareMonReceivedMail", "CheckDaycareMonReceivedMail"},
        {"ScrSpecial_BeginCyclingRoadChallenge", "Special_BeginCyclingRoadChallenge"},
        {"ScrSpecial_AreLeadMonEVsMaxedOut", "Special_AreLeadMonEVsMaxedOut"},
        {"sub_80BBDD0", "InitSecretBaseDecorationSprites"},     //  src/secret_base.c, the same body
    };
    return MAP;
}
//  Only pokeruby has these, or under a name that says nothing. The first ones
//  show, sound or keep the weather, the others answer 0 to a new player.
const std::set<std::string>& ruby_quiet_specials(){
    static const std::set<std::string> LIST = {
        "SetRoute119Weather", "SetRoute123Weather", "WaitWeather", "sub_80818A4", "sub_80818FC", "sub_8081924",
        "BufferRandomHobbyOrLifestyleString", "BufferStreakTrainerText", "RemoveCameraDummy", "SpawnCameraDummy",
        "TV_CopyNicknameToStringVar1AndEnsureTerminated",
    };
    return LIST;
}
const std::set<std::string>& ruby_no_specials(){
    static const std::set<std::string> LIST = {
        "IsTVShowInSearchOfTrainersAiring", "GetPlayerTrainerIdOnesDigit", "IsMirageIslandPresent", "CountPlayerMuseumPaintings",
    };
    return LIST;
}
//  Another screen until the player leaves it.
const std::set<std::string>& ruby_screens(){
    static const std::set<std::string> LIST = {
        "PlayerPC", "BedroomPC", "ShowPokemonStorageSystem", "AccessHallOfFamePC", "ScrSpecial_ViewWallClock", "FieldShowRegionMap",
        "ShowEasyChatScreen", "ChangePokemonNickname", "SaveGame",
    };
    return LIST;
}

enum class Played{
    HEAL_PARTY, CHOOSE_STARTER, WALL_CLOCK, WALLY_BATTLE, LOAD_WALLY, SAVE_PARTY, LOAD_PARTY, TRAINER_APPROACH, INTRO_SPEECH,
    CANNOT_BATTLE_SPEECH, SECOND_TRAINER, TRY_TRAINER_SCRIPT, FACE_TRAINER, TWO_POKEMON, TRAINER_FLAG, BATTLE_MODE, OUTCOME,
    REMATCH_BATTLE, FACING, NO_BIKE, FALL, CABLE_CAR_WARP, CABLE_CAR, BIRCH_STATE, HIDDEN_ITEM, RUSTURF, MAUVILLE_SWITCH,
    MAUVILLE_BARRIERS, MAUVILLE_OFF, PETALBURG_SLIDE, PETALBURG_UNLOCK, FROM_DEWFORD, MIRAGE_TOWER, NATIONAL_DEX, ROCK_SMASH,
    PARTY_COUNT, ALIVE_COUNT, SPECIES, STARTER_THERE, TM_NAME, BERRIES, LIST, PARTY_SCREEN, WHITE_OUT, PICK_BERRY, FACE_PLAYER,
    //  Ruby and Sapphire
    HOME_TV, FLASH, TRICK_HOUSE_END, TRICK_HOUSE_END_OFF,
};

const std::unordered_map<std::string, Played>& played_specials(){
    static const std::unordered_map<std::string, Played> MAP = {
        {"HealPlayerParty", Played::HEAL_PARTY}, {"ChooseStarter", Played::CHOOSE_STARTER}, {"StartWallClock", Played::WALL_CLOCK},
        {"StartWallyTutorialBattle", Played::WALLY_BATTLE}, {"LoadWallyZigzagoon", Played::LOAD_WALLY},
        {"SavePlayerParty", Played::SAVE_PARTY}, {"LoadPlayerParty", Played::LOAD_PARTY}, {"DoTrainerApproach", Played::TRAINER_APPROACH},
        {"ShowTrainerIntroSpeech", Played::INTRO_SPEECH}, {"ShowTrainerCantBattleSpeech", Played::CANNOT_BATTLE_SPEECH},
        {"TryPrepareSecondApproachingTrainer", Played::SECOND_TRAINER}, {"ShouldTryGetTrainerScript", Played::TRY_TRAINER_SCRIPT},
        {"SetTrainerFacingDirection", Played::FACE_TRAINER}, {"HasEnoughMonsForDoubleBattle", Played::TWO_POKEMON},
        {"GetTrainerFlag", Played::TRAINER_FLAG}, {"GetTrainerBattleMode", Played::BATTLE_MODE}, {"GetBattleOutcome", Played::OUTCOME},
        {"BattleSetup_StartRematchBattle", Played::REMATCH_BATTLE}, {"GetPlayerFacingDirection", Played::FACING},
        {"GetPlayerAvatarBike", Played::NO_BIKE}, {"DoFallWarp", Played::FALL}, {"CableCarWarp", Played::CABLE_CAR_WARP},
        {"CableCar", Played::CABLE_CAR}, {"InitBirchState", Played::BIRCH_STATE}, {"SetHiddenItemFlag", Played::HIDDEN_ITEM},
        {"TryUpdateRusturfTunnelState", Played::RUSTURF}, {"MauvilleGymPressSwitch", Played::MAUVILLE_SWITCH},
        {"MauvilleGymSetDefaultBarriers", Played::MAUVILLE_BARRIERS}, {"MauvilleGymDeactivatePuzzle", Played::MAUVILLE_OFF},
        {"PetalburgGymSlideOpenRoomDoors", Played::PETALBURG_SLIDE}, {"PetalburgGymUnlockRoomDoors", Played::PETALBURG_UNLOCK},
        {"ResetHealLocationFromDewford", Played::FROM_DEWFORD}, {"SetMirageTowerVisibility", Played::MIRAGE_TOWER},
        {"EnableNationalPokedex", Played::NATIONAL_DEX}, {"RockSmashWildEncounter", Played::ROCK_SMASH},
        {"CalculatePlayerPartyCount", Played::PARTY_COUNT}, {"CountPartyNonEggMons", Played::ALIVE_COUNT},
        {"CountPartyAliveNonEggMons", Played::ALIVE_COUNT}, {"CountPartyAliveNonEggMons_IgnoreVar0x8004Slot", Played::ALIVE_COUNT},
        {"ScriptGetPartyMonSpecies", Played::SPECIES}, {"IsStarterInParty", Played::STARTER_THERE}, {"BufferTMHMMoveName", Played::TM_NAME},
        {"PlayerHasBerries", Played::BERRIES}, {"HasAtLeastOneBerry", Played::BERRIES}, {"ScriptMenu_CreatePCMultichoice", Played::LIST},
        {"ScriptMenu_CreateStartMenuForPokenavTutorial", Played::LIST}, {"ShowScrollableMultichoice", Played::LIST},
        {"ChoosePartyMon", Played::PARTY_SCREEN}, {"ChooseMonForMoveRelearner", Played::PARTY_SCREEN},
        {"ChooseMonForMoveTutor", Played::PARTY_SCREEN}, {"SetCB2WhiteOut", Played::WHITE_OUT},
        {"ObjectEventInteractionPickBerryTree", Played::PICK_BERRY}, {"Script_FacePlayer", Played::FACE_PLAYER},
        //  Ruby and Sapphire
        {"CheckForBigMovieOrEmergencyNewsOnTV", Played::HOME_TV}, {"sub_807E25C", Played::FLASH},
        {"SetTrickHouseEndRoomFlag", Played::TRICK_HOUSE_END}, {"ResetTrickHouseEndRoomFlag", Played::TRICK_HOUSE_END_OFF},
    };
    return MAP;
}

const char* const STARTERS[] = {"SPECIES_TREECKO", "SPECIES_TORCHIC", "SPECIES_MUDKIP"};
const char* const FACE_TYPES[] = {
    "MOVEMENT_TYPE_NONE", "MOVEMENT_TYPE_FACE_DOWN", "MOVEMENT_TYPE_FACE_UP", "MOVEMENT_TYPE_FACE_LEFT", "MOVEMENT_TYPE_FACE_RIGHT",
};
//  sMauvilleGymSwitchCoords
const int MAUVILLE_SWITCHES[4][2] = {{0, 15}, {4, 12}, {3, 9}, {8, 9}};

}


//  Trainer battles (src/battle_setup.c)

//  BattleSetup_ConfigureTrainerBattle: reads the battle's data and returns the
//  script that plays it, 0 for one that only sets the data.
uint32_t EmeraldWorld::configure_trainer_battle(Context& ctx){
    int type = read_byte(ctx);
    int trainer = read_half(ctx);
    int local_id = read_half(ctx);
    std::vector<uint32_t> pointers;
    for (int i = 0; i < m_code.trainer_battle_pointers(type); i++){
        pointers.push_back(read_word(ctx));
    }
    auto is = [&](std::initializer_list<const char*> names){
        return std::any_of(names.begin(), names.end(), [&](const char* name){
            return number(("TRAINER_BATTLE_" + std::string(name)).c_str()) == type;
        });
    };
    //  Two trainers at once: only Emerald.
    const bool second = !ruby() && is({"SET_TRAINER_B"});
    const bool only_data = !ruby() && is({"SET_TRAINER_A", "SET_TRAINER_B"});
    bool no_intro = is({"SINGLE_NO_INTRO_TEXT"});
    bool two = is({"DOUBLE", "REMATCH_DOUBLE", "CONTINUE_SCRIPT_DOUBLE", "CONTINUE_SCRIPT_DOUBLE_NO_MUSIC"});
    uint32_t script = m_code.trainer_battle_has_script(type) ? pointers.back() : 0;
    m_battle_mode = type;
    m_after_battle = ctx.at;
    m_cannot_battle = two ? pointers.at(2) : 0;
    if (second || (m_approaching_now == 1 && !two && !no_intro)){
        m_trainer_b = trainer;
        m_intro_b = pointers.at(0);
        m_script_b = script;
    }else{
        m_trainer_a = trainer;
        m_intro_a = no_intro ? 0 : pointers.at(0);
        m_script_a = script;
    }
    if (local_id != 0){
        //  SetMapVarsToTrainer
        set_var(number("VAR_LAST_TALKED"), local_id);
        m_selected_object = local_id;
    }
    if (only_data){
        return 0;
    }
    return m_code.address(
        no_intro ? "EventScript_DoNoIntroTrainerBattle" :
        is({"REMATCH_DOUBLE"}) ? "EventScript_TryDoDoubleRematchBattle" :
        is({"REMATCH"}) ? "EventScript_TryDoRematchBattle" :
        two ? "EventScript_TryDoDoubleTrainerBattle" : "EventScript_TryDoNormalTrainerBattle");
}

//  DoTrainerApproach (src/trainer_see.c): the exclamation mark, then the
//  trainer walks up to the player, both turn to each other, and the trainer
//  stays there.
void EmeraldWorld::trainer_approach(){
    if (static_cast<size_t>(m_approaching_now) >= m_approaching.size()){
        return;
    }
    const Approach coming = m_approaching[static_cast<size_t>(m_approaching_now)];
    Object* trainer = object(coming.local_id);
    if (trainer == nullptr){
        return;
    }
    if (coming.facing != 0){
        trainer->facing = static_cast<Direction>(coming.facing);
    }
    trainer->x += dx(trainer->facing) * (coming.distance - 1);
    trainer->y += dy(trainer->facing) * (coming.distance - 1);
    trainer->home_x = trainer->x;
    trainer->home_y = trainer->y;
    int elevation = elevation_at(trainer->x, trainer->y);
    if (elevation != 15){
        trainer->elevation = elevation;
    }
    trainer->movement_type = number(FACE_TYPES[trainer->facing]);
    for (Template& t : m_templates){
        if (t.local_id == trainer->local_id){
            t.x = trainer->x;
            t.y = trainer->y;
            t.movement_type = trainer->movement_type;
        }
    }
    m_facing = opposite(trainer->facing);
    pass(EXCLAMATION_FRAMES, false);
    pass(WALK_FRAMES * (coming.distance - 1) + 2, true);
}

int EmeraldWorld::party_state() const{
    int usable = 0;
    for (const Pokemon& pokemon : m_party){
        usable += pokemon.egg ? 0 : 1;
    }
    return usable >= 2 ? number("PLAYER_HAS_TWO_USABLE_MONS") :
        m_party.size() == 1 ? number("PLAYER_HAS_ONE_MON") : number("PLAYER_HAS_ONE_USABLE_MON");
}


//  The gyms with doors and barriers (src/field_specials.c)

void EmeraldWorld::petalburg_doors(int room, int first){
    struct Door{ int room, x, y; };
    static const Door DOORS[] = {
        {1, 1, 104}, {1, 7, 104}, {2, 1, 78}, {2, 7, 78}, {3, 1, 91}, {3, 7, 91}, {4, 7, 39}, {5, 1, 52}, {5, 7, 52}, {6, 1, 65},
        {7, 7, 13}, {8, 1, 26},
    };
    for (const Door& door : DOORS){
        if (door.room == room){
            set_metatile(door.x, door.y, first | IMPASSABLE);
            set_metatile(door.x, door.y + 1, (first + METATILE_ROW_WIDTH) | IMPASSABLE);
        }
    }
}

void EmeraldWorld::press_mauville_switch(){
    for (int i = 0; i < 4; i++){
        set_metatile(MAUVILLE_SWITCHES[i][0], MAUVILLE_SWITCHES[i][1], number(i == var("VAR_0x8004") ?
            "METATILE_MauvilleGym_PressedSwitch" : "METATILE_MauvilleGym_RaisedSwitch"));
    }
}

//  MauvilleGymSetDefaultBarriers turns every beam over, MauvilleGymDeactivatePuzzle
//  only puts them out.
void EmeraldWorld::turn_mauville_barriers(bool only_off){
    struct Turn{
        const char* from;
        const char* to;
        bool blocks;
        bool also_off;      //  in MauvilleGymDeactivatePuzzle too
    };
    static const Turn TURNS[] = {
        {"GreenBeamH1_On", "GreenBeamH1_Off", false, true}, {"GreenBeamH2_On", "GreenBeamH2_Off", false, true},
        {"GreenBeamH3_On", "GreenBeamH3_Off", false, true}, {"GreenBeamH4_On", "GreenBeamH4_Off", false, true},
        {"GreenBeamH1_Off", "GreenBeamH1_On", false, false}, {"GreenBeamH2_Off", "GreenBeamH2_On", false, false},
        {"GreenBeamH3_Off", "GreenBeamH3_On", true, false}, {"GreenBeamH4_Off", "GreenBeamH4_On", true, false},
        {"RedBeamH1_On", "RedBeamH1_Off", false, true}, {"RedBeamH2_On", "RedBeamH2_Off", false, true},
        {"RedBeamH3_On", "RedBeamH3_Off", false, true}, {"RedBeamH4_On", "RedBeamH4_Off", false, true},
        {"RedBeamH1_Off", "RedBeamH1_On", false, false}, {"RedBeamH2_Off", "RedBeamH2_On", false, false},
        {"RedBeamH3_Off", "RedBeamH3_On", true, false}, {"RedBeamH4_Off", "RedBeamH4_On", true, false},
        {"GreenBeamV1_On", "PoleBottom_On", true, true}, {"GreenBeamV2_On", "FloorTile", false, true},
        {"RedBeamV1_On", "PoleBottom_Off", true, true}, {"RedBeamV2_On", "FloorTile", false, true},
        {"PoleBottom_On", "GreenBeamV1_On", true, false}, {"PoleBottom_Off", "RedBeamV1_On", true, false},
        {"PoleTop_Off", "PoleTop_On", true, false}, {"PoleTop_On", "PoleTop_Off", false, true},
    };
    auto tile = [this](const std::string& name){
        return number(("METATILE_MauvilleGym_" + name).c_str());
    };
    for (int y = 5; y < 17; y++){
        for (int x = 0; x < 9; x++){
            int now = metatile_at(x, y);
            if (!only_off && now == tile("FloorTile")){
                set_metatile(x, y, IMPASSABLE |
                    tile(metatile_at(x, y - 1) == tile("GreenBeamV1_On") ? "GreenBeamV2_On" : "RedBeamV2_On"));
                continue;
            }
            for (const Turn& turn : TURNS){
                if (tile(turn.from) == now && (turn.also_off || !only_off)){
                    set_metatile(x, y, tile(turn.to) | (turn.blocks ? IMPASSABLE : 0));
                    break;
                }
            }
        }
    }
    if (only_off){
        for (const auto& place : MAUVILLE_SWITCHES){
            set_metatile(place[0], place[1], tile("PressedSwitch"));
        }
    }
}


//  The C functions of data/specials.inc. Returns what specialvar stores.

int EmeraldWorld::special(const std::string& called){
    const int RESULT = number("VAR_RESULT");
    auto other = ruby() ? ruby_names().find(called) : ruby_names().end();
    const std::string& name = other != ruby_names().end() ? other->second : called;
    auto it = played_specials().find(name);
    if (it == played_specials().end() && ruby()){
        if (ruby_screens().count(name) != 0){
            m_screen = name;
            m_wait = Wait::SCREEN;
            return 0;
        }
        const bool quiet = quiet_specials().count(name) != 0 || ruby_quiet_specials().count(name) != 0;
        const bool no = no_specials().count(name) != 0 || ruby_no_specials().count(name) != 0;
        if (!quiet){
            set_var(RESULT, 0);
        }
        if (!quiet && !no){
            //  (Emerald's names say more, and SPECIAL_WAITSTATE_* whether the
            //  script waits. Here somebody has to look.)
            event(Event::Kind::PROBLEM, "special " + name);
        }
        return 0;
    }
    if (it == played_specials().end()){
        if (quiet_specials().count(name) != 0){
            return 0;
        }
        set_var(RESULT, 0);
        if (no_specials().count(name) != 0){
            return 0;
        }
        event(Event::Kind::NOT_MODELLED, "special " + name);
        std::string waits = "SPECIAL_WAITSTATE_" + name;
        if (m_code.has_constant(waits) && number(waits.c_str()) != 0){
            m_screen = name;        //  most of them open a screen
            m_wait = Wait::SCREEN;
        }
        return 0;
    }
    auto battle = [&](Battle::Kind kind, int trainer){
        m_battle = Battle();
        m_battle.kind = kind;
        m_battle.trainer_a = trainer;
        m_text_box = false;
        event(Event::Kind::BATTLE, battle_name());
        m_wait = Wait::BATTLE;
    };
    auto screen = [&](const char* what){
        m_screen = what;
        m_wait = Wait::SCREEN;
    };
    Object* selected = m_selected_object < 0 ? nullptr : object(m_selected_object);
    int result = 0;
    switch (it->second){
    case Played::HEAL_PARTY:
        event(Event::Kind::HEAL, "");
        break;
    case Played::CHOOSE_STARTER:
        screen("STARTER");
        break;
    case Played::WALL_CLOCK:
        screen("WALL_CLOCK");
        break;
    case Played::PARTY_SCREEN:
        screen("PARTY");
        break;
    case Played::LIST:
        //  ScriptMenu_CreateStartMenuForPokenavTutorial: the start menu.
        list(name == "ScriptMenu_CreateStartMenuForPokenavTutorial" ? number("MULTI_FORCED_START_MENU") : -1, 0, false);
        m_wait = Wait::CHOICE;
        break;
    case Played::WALLY_BATTLE:
        battle(Battle::Kind::TUTORIAL, 0);
        break;
    case Played::REMATCH_BATTLE:
        battle(Battle::Kind::TRAINER, m_trainer_a);
        break;
    case Played::LOAD_WALLY:
        if (m_party.empty()){
            m_party.emplace_back();
        }
        m_party[0] = Pokemon();
        m_party[0].species = number("SPECIES_ZIGZAGOON");
        m_party[0].level = 7;
        break;
    case Played::SAVE_PARTY:
        m_saved_party = m_party;
        break;
    case Played::LOAD_PARTY:
        m_party = m_saved_party;
        break;
    case Played::TRAINER_APPROACH:
        trainer_approach();
        break;
    case Played::INTRO_SPEECH:
        message(m_approaching_now == 0 ? m_intro_a : m_intro_b, 0);
        break;
    case Played::CANNOT_BATTLE_SPEECH:
        message(m_cannot_battle, 0);
        break;
    case Played::SECOND_TRAINER:
        //  TryPrepareSecondApproachingTrainer
        if (m_approaching.size() == 2 && m_approaching_now == 0){
            m_approaching_now = 1;
            m_selected_object = m_approaching[1].local_id;
            set_var(RESULT, 1);
        }else{
            m_approaching_now = 0;
            set_var(RESULT, 0);
        }
        break;
    case Played::TRY_TRAINER_SCRIPT:
        //  ShouldTryGetTrainerScript: the script of the second trainer.
        m_check_script_b = m_possible_scripts > 1;
        m_possible_scripts = m_possible_scripts > 1 ? 0 : m_possible_scripts;
        set_var(RESULT, m_check_script_b ? 1 : 0);
        break;
    case Played::FACE_TRAINER:
        if (selected != nullptr){
            selected->movement_type = number(FACE_TYPES[selected->facing]);
        }
        break;
    case Played::FACE_PLAYER:
        if (selected != nullptr){
            selected->facing = opposite(m_facing);
        }
        break;
    case Played::TWO_POKEMON:
        set_var(RESULT, party_state());
        break;
    case Played::TRAINER_FLAG:
        result = trainer_defeated(m_trainer_a) ? 1 : 0;
        break;
    case Played::BATTLE_MODE:
        result = m_battle_mode;
        break;
    case Played::OUTCOME:
        result = m_battle_outcome;
        break;
    case Played::FACING:
        result = m_facing;
        break;
    case Played::NO_BIKE:
        break;
    case Played::FALL:
        m_next_exit = Exit::STAY;
        m_warping = true;
        pass(FALL_FRAMES, true);
        break;
    case Played::CABLE_CAR_WARP:
        m_next_warp = {number(var("VAR_0x8004") != 0 ? "MAP_ROUTE112_CABLE_CAR_STATION" : "MAP_MT_CHIMNEY_CABLE_CAR_STATION"), -1, 6, 4};
        break;
    case Played::CABLE_CAR:
        m_next_exit = Exit::DEFAULT;
        m_warping = true;
        pass(CABLE_CAR_FRAMES, true);
        break;
    case Played::BIRCH_STATE:
        set_var(number("VAR_BIRCH_STATE"), 0);
        break;
    case Played::HIDDEN_ITEM:
        set_flag(var("VAR_0x8004"), true);
        break;
    case Played::RUSTURF:
        //  TryUpdateRusturfTunnelState
        if (!flag("FLAG_RUSTURF_TUNNEL_OPENED") && m_map == number("MAP_RUSTURF_TUNNEL")){
            if (flag("FLAG_HIDE_RUSTURF_TUNNEL_ROCK_1")){
                set_var(number("VAR_RUSTURF_TUNNEL_STATE"), 4);
                result = 1;
            }else if (flag("FLAG_HIDE_RUSTURF_TUNNEL_ROCK_2")){
                set_var(number("VAR_RUSTURF_TUNNEL_STATE"), 5);
                result = 1;
            }
        }
        break;
    case Played::MAUVILLE_SWITCH:
        press_mauville_switch();
        break;
    case Played::MAUVILLE_BARRIERS:
        turn_mauville_barriers(false);
        break;
    case Played::MAUVILLE_OFF:
        turn_mauville_barriers(true);
        break;
    case Played::PETALBURG_SLIDE:
        pass(SLIDING_DOOR_FRAMES, true);
        petalburg_doors(var("VAR_0x8004"), number("METATILE_PetalburgGym_SlidingDoor_Frame4"));
        break;
    case Played::PETALBURG_UNLOCK:
        petalburg_doors(var("VAR_0x8004"), number("METATILE_PetalburgGym_SlidingDoor_Frame4"));
        break;
    case Played::FROM_DEWFORD:
        if (m_heal_warp.map == number("MAP_DEWFORD_TOWN")){
            m_heal_warp = m_heal_places.at(static_cast<size_t>(number("HEAL_LOCATION_PETALBURG_CITY")));
        }
        break;
    case Played::MIRAGE_TOWER:
        //  SetMirageTowerVisibility
        set_flag(number("FLAG_MIRAGE_TOWER_VISIBLE"), var("VAR_MIRAGE_TOWER_STATE") == 0 && flag("FLAG_FORCE_MIRAGE_TOWER_VISIBLE"));
        event(Event::Kind::RANDOM, "whether the Mirage Tower is there");
        break;
    case Played::NATIONAL_DEX:
        set_var(number("VAR_NATIONAL_DEX"), 0x302);
        set_flag(number("FLAG_SYS_NATIONAL_DEX"), true);
        break;
    case Played::ROCK_SMASH:
        set_var(RESULT, 0);
        event(Event::Kind::RANDOM, "a wild Pokemon under the rock");
        break;
    case Played::PARTY_COUNT:
        result = static_cast<int>(m_party.size());
        break;
    case Played::ALIVE_COUNT:
        for (size_t i = 0; i < m_party.size(); i++){
            bool counts = !m_party[i].egg && (name != "CountPartyAliveNonEggMons_IgnoreVar0x8004Slot" || static_cast<int>(i) != var("VAR_0x8004"));
            result += counts ? 1 : 0;
        }
        break;
    case Played::SPECIES:{
        size_t slot = static_cast<size_t>(var("VAR_0x8004"));
        result = slot < m_party.size() ? m_party[slot].species : 0;
        break;
    }
    case Played::STARTER_THERE:{
        int starter = number(STARTERS[std::clamp(var("VAR_STARTER_MON"), 0, 2)]);
        for (const Pokemon& pokemon : m_party){
            result = pokemon.species == starter ? 1 : result;
        }
        break;
    }
    case Played::TM_NAME:{
        int item = var("VAR_0x8004");
        result = item >= number("ITEM_TM01") && item <= number("ITEM_HM08") ? 1 : 0;
        break;
    }
    case Played::BERRIES:
        for (const auto& [item, count] : m_bag){
            result = count > 0 && item >= number("FIRST_BERRY_INDEX") && item <= number("LAST_BERRY_INDEX") ? 1 : result;
        }
        set_var(RESULT, result);
        break;
    case Played::WHITE_OUT:
        m_next_warp = m_heal_warp;
        m_next_exit = Exit::STAY;
        m_warping = true;
        break;
    case Played::PICK_BERRY:
        set_var(number("VAR_0x8004"), 0);
        event(Event::Kind::NOT_MODELLED, "berry trees");
        break;
    case Played::HOME_TV:{
        //  src/tv.c: 1 the news of the roaming Pokemon, 2 the film.
        const bool home = m_map == number(m_female ? "MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F" : "MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F");
        result = !home ? 0 : !flag("FLAG_SYS_TV_LATI") && flag("FLAG_SYS_TV_HOME") ? 2 : 1;
        break;
    }
    case Played::FLASH:
        pass(FLASH_FRAMES, true);
        break;
    case Played::TRICK_HOUSE_END:
    case Played::TRICK_HOUSE_END_OFF:
        //  src/field_specials.c has the number of the flag itself.
        set_var(number("VAR_0x8004"), 0x259);
        set_flag(0x259, it->second == Played::TRICK_HOUSE_END);
        break;
    }
    return result;
}


//  All scripts of these maps, read but not run.
std::vector<std::string> EmeraldWorld::check_scripts(const std::vector<std::string>& folders, size_t& commands){
    std::vector<uint32_t> entries;
    std::vector<std::string> out;
    std::vector<std::string> labels = {
        "EventScript_ResetAllMapFlags", "EventScript_FallDownHole", "EventScript_FallDownHoleMtPyre", "EventScript_UseSurf",
        "EventScript_TryDoNormalTrainerBattle", "EventScript_TryDoDoubleTrainerBattle", "EventScript_DoNoIntroTrainerBattle",
        "EventScript_TryDoRematchBattle", "EventScript_TryDoDoubleRematchBattle", "EventScript_PC",
    };
    static const std::vector<std::string> EMERALD_LABELS = {
        "EventScript_HiddenItemScript", "EventScript_StartTrainerApproach", "EventScript_TryGetTrainerScript", "EventScript_TV",
        "MauvilleCity_EventScript_RegisterWallyCall", "RustboroCity_Gym_EventScript_RegisterRoxanne",
    };
    static const std::vector<std::string> RUBY_LABELS = {
        "EventScript_HiddenItem", "EventScript_StartTrainerBattle", "Event_TV", "EventScript_WhiteOut", "gUnknown_081C6C02",
        "S_RunningShoesManual", "EventScript_RegionMap", "EventScript_PictureBookshelf", "EventScript_Bookshelf",
        "EventScript_PokemonCenterBookshelf", "EventScript_Vase", "EventScript_EmptyTrashCan", "EventScript_ShopShelf", "EventScript_Blueprint",
    };
    const std::vector<std::string>& more = ruby() ? RUBY_LABELS : EMERALD_LABELS;
    labels.insert(labels.end(), more.begin(), more.end());
    for (const std::string& label : labels){
        entries.push_back(m_code.address(label));
    }
    for (const auto& [id, folder] : m_folder_of){
        bool wanted = folders.empty();
        for (const std::string& name : folders){
            wanted = wanted || folder == name || (folder.compare(0, name.size() + 1, name + "_") == 0);
        }
        if (!wanted){
            continue;
        }
        try{
            const Map& data = map(id);
            for (uint32_t at = data.scripts; at != 0 && m_code.read8(at) != 0; at += 5){
                int type = m_code.read8(at);
                uint32_t script = m_code.read32(at + 1);
                if (type != number("MAP_SCRIPT_ON_FRAME_TABLE") && type != number("MAP_SCRIPT_ON_WARP_INTO_MAP_TABLE")){
                    entries.push_back(script);
                    continue;
                }
                for (uint32_t line = script; m_code.read16(line) != 0; line += 8){
                    entries.push_back(m_code.read32(line + 4));
                }
            }
            for (const Template& t : data.templates){
                entries.push_back(t.script);
            }
            for (const CoordEvent& coord : data.coords){
                entries.push_back(coord.script);
            }
            for (const BgEvent& sign : data.signs){
                entries.push_back(sign.script);
            }
        }catch (const std::exception& error){
            out.emplace_back(folder + ": " + error.what());
        }
    }
    std::set<int> used;
    std::vector<std::string> found = m_code.check(entries, commands, &used);
    out.insert(out.end(), found.begin(), found.end());
    m_unknown_specials.clear();
    for (int index : used){
        const std::string& called = m_code.specials()[static_cast<size_t>(index)];
        auto other = ruby() ? ruby_names().find(called) : ruby_names().end();
        const std::string& name = other != ruby_names().end() ? other->second : called;
        if (ruby() && (ruby_quiet_specials().count(name) != 0 || ruby_no_specials().count(name) != 0 || ruby_screens().count(name) != 0)){
            continue;
        }
        if (played_specials().count(name) == 0 && quiet_specials().count(name) == 0 && no_specials().count(name) == 0){
            m_unknown_specials.insert(name);
        }
    }
    return out;
}



}
}

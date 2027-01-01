/*  Game Boy Story Generator: Gold, Silver, Crystal: machine code that the scripts call
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "special Name" and "callasm Name": what each does to the game, after the
 *  files that they stand in (engine/events/ above all). What is not in one of
 *  the lists below is not known: note(), and "--unknown" of the check.
 *
 */

#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


//
//  The lists
//

//  Only seen or heard, or for a second console.
bool Game::harmless(const std::string& special){
    static const std::set<std::string> NAMES = {
        "RestartMapMusic", "FadeOutMusic", "UpdateTimePals", "ReloadSpritesNoPalettes", "PlayMapMusic", "SetPlayerPalette", "StubbedTrainerRankings_Healings",
        "PlayCurMonCry", "WaitSFX", "PlaySlowCry", "LoadMapPalettes", "UpdateSprites", "RefreshSprites", "ClearBGPalettes", "UnlockMysteryGift",
        "ToggleMaptileDecorations", "ToggleDecorationsVisibility", "UpdatePlayerSprite", "LoadUsedSpritesGFX", "ActivateFishingSwarm", "GameCornerPrizeMonCheckDex",
        "SampleKenjiBreakCountdown", "StubbedTrainerRankings_Splash",
    };
    return NAMES.count(special) != 0;
}
const std::unordered_map<std::string, Game::Special>& Game::specials(){
    static const std::unordered_map<std::string, Special> NAMES = {
#define GEN2_ONE(name) {#name, &Game::special_##name},
        GEN2_SPECIALS(GEN2_ONE)
#undef GEN2_ONE
        {"FadeOutToBlack", &Game::special_Fade}, {"FadeInFromBlack", &Game::special_Fade}, {"FadeOutToWhite", &Game::special_Fade},
        {"FadeInFromWhite", &Game::special_Fade}, {"DisplayCoinCaseBalance", &Game::special_PlaceMoneyTopRight},
        {"DisplayMoneyAndCoinBalance", &Game::special_PlaceMoneyTopRight}, {"DayCareMan", &Game::special_NothingToday}, {"DayCareLady", &Game::special_NothingToday},
        {"DayCareManOutside", &Game::special_NothingToday}, {"MoveTutor", &Game::special_NothingToday}, {"CheckPokerus", &Game::special_NothingToday},
        {"CheckCaughtCelebi", &Game::special_NothingToday}, {"TrainerHouse", &Game::special_NothingToday}, {"CheckMysteryGift", &Game::special_NothingToday},
        {"CheckLuckyNumberShowFlag", &Game::special_NothingToday}, {"CheckForLuckyNumberWinners", &Game::special_NothingToday},
        {"PrintTodaysLuckyNumber", &Game::special_NothingToday}, {"ResetLuckyNumberShowFlag", &Game::special_NothingToday},
        {"CheckFirstMonIsEgg", &Game::special_CheckFirstMonIsEgg}, {"SlotMachine", &Game::special_LookAtScreen}, {"CardFlip", &Game::special_LookAtScreen},
        {"UnownPuzzle", &Game::special_LookAtScreen}, {"OverworldTownMap", &Game::special_LookAtScreen}, {"Diploma", &Game::special_LookAtScreen},
        {"DisplayLinkRecord", &Game::special_LookAtScreen}, {"DisplayUnownWords", &Game::special_LookAtScreen},
        {"HoOhChamber", &Game::special_NothingToday}, {"OmanyteChamber", &Game::special_NothingToday},
    };
    return NAMES;
}
const std::unordered_map<std::string, Game::Special>& Game::routines(){
    static const std::unordered_map<std::string, Special> NAMES = {
        {"StartMenu", &Game::routine_StartMenu}, {"SelectMenu", &Game::routine_SelectMenu}, {"EnableWildEncounters", &Game::routine_EnableWildEncounters},
        {"OverworldHatchEgg", &Game::routine_OverworldHatchEgg}, {"TrainerWalkToPlayer", &Game::routine_TrainerWalkToPlayer},
        {"FindItemInBallScript.TryReceiveItem", &Game::routine_ItemBall}, {"SetMemEvent", &Game::routine_SetMemEvent}, {"GetPartyNickname", &Game::routine_GetPartyNickname},
        {"CutDownTreeOrGrass", &Game::routine_CutDownTree}, {"DisappearWhirlpool", &Game::routine_DisappearWhirlpool}, {"BlindingFlash", &Game::routine_BlindingFlash},
        {"Script_UsedWaterfall.CheckContinueWaterfall", &Game::routine_CheckContinueWaterfall}, {"SetStrengthFlag", &Game::routine_SetStrengthFlag},
        {"TryStrengthOW", &Game::routine_TryStrength}, {"Fishing_CheckFacingUp", &Game::routine_CheckFacingUp}, {"GetCurTreeFruit", &Game::routine_GetCurTreeFruit},
        {"TryResetFruitTrees", &Game::routine_TryResetFruitTrees}, {"CheckFruitTree", &Game::routine_CheckFruitTree}, {"PickedFruitTree", &Game::routine_PickedFruitTree},
        {"TreeMonEncounter", &Game::routine_TreeMonEncounter}, {"RockMonEncounter", &Game::routine_RockMonEncounter}, {"HasRockSmash", &Game::routine_HasRockSmash},
        {"SweetScentEncounter", &Game::routine_SweetScentEncounter}, {"AskCutScript.CheckMap", &Game::routine_CheckCutMap}, {"FlyToAnim", &Game::routine_ShortWait},
        {"FlyFromAnim", &Game::routine_ShortWait}, {"ShakeHeadbuttTree", &Game::routine_ShortWait}, {"ItemFinder.ItemfinderSound", &Game::routine_ShortWait},
        {"GetWhiteoutSpawn", &Game::routine_GetWhiteoutSpawn}, {"HalveMoney", &Game::routine_HalveMoney},
        {"DoPoisonStep.CheckWhitedOut", &Game::routine_CheckWhitedOut}, {"RingTwice_StartCall", &Game::routine_RingTwice}, {"HangUp", &Game::routine_HangUp},
        {"Script_SpecialElmCall.LoadElmScript", &Game::routine_LoadElmScript}, {"Script_SpecialBillCall.LoadBillScript", &Game::routine_LoadBillScript},
        {"_Squirtbottle.CheckCanUseSquirtbottle", &Game::routine_CheckCanUseSquirtbottle},
        //  Only seen or heard.
        {"PutTheRodAway", &Game::routine_Nothing}, {"SkipUpdateMapSprites", &Game::routine_Nothing}, {"OverworldBGMap", &Game::routine_Nothing},
        {"BattleBGMap", &Game::routine_Nothing}, {"LoadFishingGFX", &Game::routine_Nothing}, {"InitCallReceiveDelay", &Game::routine_Nothing},
        {"HideSprites", &Game::routine_Nothing}, {"GiveItemScript_DummyFunction", &Game::routine_Nothing}, {"UsedSurfScript.stubbed_fn", &Game::routine_Nothing},
        {"FlyFunction.ReturnFromFly", &Game::routine_Nothing}, {"DoPoisonStep.PlayPoisonSFX", &Game::routine_Nothing},
    };
    return NAMES;
}
Task<bool> Game::run_special(std::string name){
    const auto found = specials().find(name);
    if (found == specials().end()){
        co_await Frames{2};
        co_return harmless(name);
    }
    co_await (this->*found->second)();
    co_return true;
}
Task<bool> Game::run_routine(std::string name){
    const auto found = routines().find(name);
    if (found == routines().end()){
        co_return false;
    }
    co_await (this->*found->second)();
    co_return true;
}


//
//  Specials
//

Task<void> Game::special_Fade(){
    co_await Frames{24};
}
Task<void> Game::special_NothingToday(){
    set(m_at.wScriptVar, 0);
    co_await one_frame();
}
//  A whole screen that B leaves.
Task<void> Game::special_LookAtScreen(){
    const Cells below = m_cells;
    clear_screen();
    window_on();
    while (true){
        co_await one_frame();
        poll();
        if (pressed(A | B)){
            break;
        }
    }
    m_cells = below;
    m_dirty = true;
    set(m_at.wScriptVar, 0);
}
Task<void> Game::special_HealParty(){
    restore_all();
    co_await one_frame();
}
Task<void> Game::special_HealMachineAnim(){
    co_await Frames{30 * team_size() + 220};
}
Task<void> Game::special_BillsGrandfather(){
    const Cells below = m_cells;
    const int member = co_await team_menu("Which <PKMN>?");
    m_cells = below;
    m_dirty = true;
    set(m_at.wScriptVar, member < 0 ? 0 : species_of(member));
    if (member >= 0 && !is_egg(member)){
        set_buffer(0, species(species_of(member)).name);
    }
}
Task<void> Game::groom(std::string table){
    const Cells below = m_cells;
    const int member = co_await team_menu("Which <PKMN>?");
    m_cells = below;
    m_dirty = true;
    if (member < 0 || is_egg(member)){
        set(m_at.wScriptVar, member < 0 ? 0 : 1);
        co_return;
    }
    set_buffer(0, nickname(member));
    int roll = random(256);
    const std::vector<int64_t> rows = text().numbers(text().find(table));
    for (size_t c = 0; c + 2 < rows.size(); c += 3){
        roll -= (int)rows[c] & 0xff;
        if (roll < 0 || c + 5 >= rows.size()){
            set(m_at.wScriptVar, rows[c + 1]);
            add_happiness(member, (int)rows[c + 2]);
            break;
        }
    }
}
Task<void> Game::special_OlderHaircutBrother(){ co_await groom("HappinessData_OlderHaircutBrother"); }
Task<void> Game::special_YoungerHaircutBrother(){ co_await groom("HappinessData_YoungerHaircutBrother"); }
Task<void> Game::special_DaisysGrooming(){ co_await groom("HappinessData_DaisysGrooming"); }

Task<void> Game::special_GetFirstPokemonHappiness(){
    for (int c = 0; c < team_size(); c++){
        if (!is_egg(c)){
            set(m_at.wScriptVar, get(mon(c) + Mon::HAPPINESS));
            set_buffer(0, species(species_of(c)).name);
            break;
        }
    }
    co_await one_frame();
}
Task<void> Game::special_CheckFirstMonIsEgg(){
    set(m_at.wScriptVar, team_size() > 0 && is_egg(0) ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::special_WarpToSpawnPoint(){
    set(m_at.wStatusFlags2, get(m_at.wStatusFlags2) & ~(1 << number("STATUSFLAGS2_SAFARI_GAME_F") | 1 << number("STATUSFLAGS2_BUG_CONTEST_TIMER_F")));
    co_await one_frame();
}
Task<void> Game::special_MapRadio(){
    window_on();
    co_await print("It's the radio.");
    co_await wait_button(false);
}
Task<void> Game::special_FindPartyMonThatSpecies(){
    const int wanted = get(m_at.wScriptVar);
    set(m_at.wScriptVar, 0);
    for (int c = 0; c < team_size(); c++){
        if (species_of(c) == wanted){
            set(m_at.wScriptVar, 1);
        }
    }
    co_await one_frame();
}
Task<void> Game::special_FindPartyMonThatSpeciesYourTrainerID(){
    const int wanted = get(m_at.wScriptVar);
    set(m_at.wScriptVar, 0);
    for (int c = 0; c < team_size(); c++){
        if (species_of(c) == wanted){
            //  (Only the first one of the kind counts.)
            set(m_at.wScriptVar, get16(mon(c) + Mon::ID) == get16(m_at.wPlayerID) ? 1 : 0);
            break;
        }
    }
    co_await one_frame();
}
Task<void> Game::special_FindPartyMonAboveLevel(){
    const int wanted = get(m_at.wScriptVar);
    set(m_at.wScriptVar, 0);
    for (int c = 0; c < team_size(); c++){
        if (!is_egg(c) && get(mon(c) + Mon::LEVEL) >= wanted){
            set(m_at.wScriptVar, 1);
        }
    }
    co_await one_frame();
}
Task<void> Game::special_FindPartyMonAtLeastThatHappy(){
    const int wanted = get(m_at.wScriptVar);
    set(m_at.wScriptVar, 0);
    for (int c = 0; c < team_size(); c++){
        if (!is_egg(c) && get(mon(c) + Mon::HAPPINESS) >= wanted){
            set(m_at.wScriptVar, 1);
        }
    }
    co_await one_frame();
}

//  In the team or in the box, caught by the player.
bool Game::owns(int kind) const{
    for (int c = 0; c < team_size(); c++){
        if (get(mon(c)) == kind && !is_egg(c) && get16(mon(c) + Mon::ID) == get16(m_at.wPlayerID)){
            return true;
        }
    }
    for (int c = 0; c < sram(m_at.sBoxCount); c++){
        if (sram(m_at.sBoxMons + c * Mon::BOX_LENGTH) == kind){
            return true;
        }
    }
    return false;
}
Task<void> Game::special_BeastsCheck(){
    set(m_at.wScriptVar, owns(number("RAIKOU")) && owns(number("ENTEI")) && owns(number("SUICUNE")) ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::special_MonCheck(){
    set(m_at.wScriptVar, owns(get(m_at.wScriptVar)) ? 1 : 0);
    co_await one_frame();
}

Task<void> Game::special_PokemonCenterPC(){
    const Cells below = m_cells;
    co_await print(player_name() + " turned on\nthe PC.\r");
    while (true){
        const std::vector<std::string> entries = {"BILL's PC", player_name() + "'s PC", "PROF.OAK's PC", "TURN OFF"};
        const int chosen = co_await column(0, 0, 15, 11, entries, 1, true, true);
        if (chosen == 0 || chosen == 4){
            break;
        }
        co_await print("The link closed.\r");
    }
    m_cells = below;
    m_dirty = true;
}
Task<void> Game::special_PlayersHousePC(){
    const Cells below = m_cells;
    co_await print(player_name() + " turned on\nthe PC.\r");
    (void)co_await column(0, 0, 15, 13, {"WITHDRAW ITEM", "DEPOSIT ITEM", "TOSS ITEM", "MAIL BOX", "DECORATION", "TURN OFF"}, 1, true, true);
    m_cells = below;
    m_dirty = true;
    set(m_at.wScriptVar, 0);
}
Task<void> Game::special_ProfOaksPCBoot(){
    co_await print("PROF.OAK's\nPOKéDEX Rating.\r");
}
Task<void> Game::special_NameRater(){
    //  Nobody gets a new name in a story: the player says no.
    co_await print(words_of("_NameRaterHelloText"));
    (void)co_await yes_no();
    co_await print(words_of("_NameRaterComeAgainText"));
}
Task<void> Game::special_MoveDeletion(){
    co_await print(words_of("_DeleterIntroText"));
    bool goes_on = co_await yes_no();
    int member = -1;
    if (goes_on){
        co_await print(words_of("_DeleterAskWhichMonText"));
        const Cells below = m_cells;
        member = co_await team_menu("Which <PKMN>?");
        m_cells = below;
        m_dirty = true;
        goes_on = member >= 0;
    }
    if (goes_on && is_egg(member)){
        co_await print(words_of("_DeleterEggText"));
        co_return;
    }
    if (goes_on && get(mon(member) + Mon::MOVES + 1) == 0){
        co_await print(words_of("_MoveKnowsOneText"));
        co_return;
    }
    if (goes_on){
        co_await print(words_of("_DeleterAskWhichMoveText"));
        std::vector<std::string> names;
        for (int c = 0; c < 4 && get(mon(member) + Mon::MOVES + c) != 0; c++){
            names.push_back(move(get(mon(member) + Mon::MOVES + c)).name);
        }
        const int chosen = co_await column(1, 1, 18, 10, names);
        goes_on = chosen > 0;
        if (goes_on){
            set_word(m_at.wStringBuffer1, names[(size_t)chosen - 1], 13);
            co_await print(words_of("_AskDeleteMoveText"));
            goes_on = co_await yes_no();
        }
        if (goes_on){
            for (int c = chosen - 1; c < 4; c++){
                set(mon(member) + Mon::MOVES + c, c < 3 ? get(mon(member) + Mon::MOVES + c + 1) : 0);
                set(mon(member) + Mon::PP + c, c < 3 ? get(mon(member) + Mon::PP + c + 1) : 0);
            }
            tell(nickname(member) + " forgets " + names[(size_t)chosen - 1]);
            co_await print(words_of("_DeleterForgotMoveText"));
            co_return;
        }
    }
    co_await print(words_of("_DeleterNoComeAgainText"));
}

Task<void> Game::special_MagnetTrain(){
    co_await Frames{500};
}
Task<void> Game::special_NameRival(){
    const std::string name = co_await naming_screen("RIVAL's NAME?", 7);
    set_word(m_at.wRivalName, name.empty() ? "SILVER" : name, 11);
}
Task<void> Game::special_InitRoamMons(){
    const char* const KINDS[3] = {"RAIKOU", "ENTEI", "SUICUNE"};
    const char* const ROUTES[3] = {"ROUTE_42", "ROUTE_37", "ROUTE_38"};
    for (int c = 0; c < (crystal() ? 2 : 3); c++){
        const int place = m_at.wRoamMon1 + 7 * c;
        const Map& there = m_data->maps[(size_t)m_data->map_index(ROUTES[c])];
        set(place, number(KINDS[c]));
        set(place + 1, 40);
        set(place + 2, there.group);
        set(place + 3, there.number);
        set(place + 4, 0);
    }
    co_await one_frame();
}
Task<void> Game::special_SnorlaxAwake(){
    bool near_it = false;
    const int BESIDE_IT[5][2] = {{33, 8}, {34, 10}, {35, 10}, {36, 8}, {36, 9}};
    for (const auto& one : BESIDE_IT){
        near_it = near_it || (one[0] == player_x() && one[1] == player_y());
    }
    set(m_at.wScriptVar, near_it && get(text().address("wMapMusic")) == number("MUSIC_POKE_FLUTE_CHANNEL") ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::special_SurfStartStep(){
    m_moves_made = {(uint8_t)(0x08 + facing()), 0x47};
    co_await one_frame();
}
Task<void> Game::special_GiveShuckle(){
    const int member = add_to_team(number("SHUCKLE"), 15, number("BERRY"), "SHUCKIE");
    if (member >= 0){
        set(mon(member) + Mon::ID, 518 >> 8);
        set(mon(member) + Mon::ID + 1, 518 & 0xff);
        set_word(m_at.wPartyMonOTs + 11 * member, "MANIA", 11);
        set_engine_flag(number("ENGINE_GOT_SHUCKIE_TODAY"), true);
    }
    set(m_at.wScriptVar, member >= 0 ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::special_ReturnShuckie(){
    const Cells below = m_cells;
    const int member = co_await team_menu("Which <PKMN>?");
    m_cells = below;
    m_dirty = true;
    int answer = number("SHUCKIE_WRONG_MON");
    if (member < 0){
        answer = number("SHUCKIE_REFUSED");
    }else if (species_of(member) == number("SHUCKLE") && big(mon(member) + Mon::ID, 2) == 518){
        if (hp_of(member) == 0){
            answer = number("SHUCKIE_FAINTED");
        }else if (get(mon(member) + Mon::HAPPINESS) >= 150){
            answer = number("SHUCKIE_HAPPY");
        }else{
            remove_member(member);
            answer = number("SHUCKIE_RETURNED");
        }
    }
    set(m_at.wScriptVar, answer);
}
Task<void> Game::special_BankOfMom(){
    const int state = get(m_at.wMomSavingMoney);
    if ((state & 0x80) == 0){
        co_await print_label("_MomLeavingText1");
        const bool saves = co_await yes_no();
        if (saves){
            co_await print_label("_MomLeavingText2");
        }
        set(m_at.wMomSavingMoney, saves ? 0x81 : 0x80);
        co_await print_label("_MomLeavingText3");
        co_return;
    }
    co_await print_label("_MomIsThisAboutYourMoneyText");
    if (co_await yes_no()){
        co_await print_label("_MomBankWhatDoYouWantToDoText");
        const int chosen = co_await column(0, 0, 10, 10, {"GET", "SAVE", "CHANGE", "CANCEL"});
        if (chosen == 3){
            co_await print_label("_MomSaveMoneyText");
            const bool saves = co_await yes_no();
            set(m_at.wMomSavingMoney, saves ? 0x81 : 0x80);
            co_await print_label(saves ? "_MomStartSavingMoneyText" : "_MomJustDoWhatYouCanText");
            co_return;
        }
        if (chosen == 1 || chosen == 2){
            note("Mom's bank: money in or out");
        }
    }
    co_await print_label("_MomJustDoWhatYouCanText");
}
Task<void> Game::special_CelebiShrineEvent(){
    co_await Frames{320};
    set(m_at.wBattleType, number("BATTLETYPE_CELEBI"));
}
Task<void> Game::special_GiveDratini(){
    const int kind = get(m_at.wScriptVar);
    if (kind < 2){
        const char* const MOVES[2][4] = {{"WRAP", "THUNDER_WAVE", "TWISTER", "EXTREMESPEED"}, {"WRAP", "LEER", "THUNDER_WAVE", "TWISTER"}};
        for (int c = team_size() - 1; c >= 0; c--){
            if (get(mon(c)) == number("DRATINI")){
                for (int k = 0; k < 4; k++){
                    set(mon(c) + Mon::MOVES + k, number(MOVES[kind][k]));
                    set(mon(c) + Mon::PP + k, move(number(MOVES[kind][k])).pp);
                }
                break;
            }
        }
    }
    co_await one_frame();
}
Task<void> Game::special_GiveOddEgg(){
    const char* const KINDS[] = {"PICHU", "CLEFFA", "IGGLYBUFF", "SMOOCHUM", "MAGBY", "ELEKID", "TYROGUE"};
    const int member = add_to_team(number(KINDS[random(7)]), 5, 0, "EGG");
    if (member >= 0){
        set(m_at.wPartySpecies + member, 0xfd);
        set(mon(member) + Mon::HAPPINESS, 20);
        set_big(mon(member) + Mon::HP, 2, 0);
    }
    co_await one_frame();
}
Task<void> Game::special_PlaceMoneyTopRight(){
    draw_money(10, 0);
    co_await one_frame();
}
Task<void> Game::special_SelectApricornForKurt(){
    const char* const KINDS[] = {"RED_APRICORN", "BLU_APRICORN", "YLW_APRICORN", "GRN_APRICORN", "WHT_APRICORN", "BLK_APRICORN", "PNK_APRICORN"};
    const Cells below = m_cells;
    set(m_at.wKurtApricornQuantity, 0);
    set(m_at.wScriptVar, 0);
    while (true){
        std::vector<int> items;
        for (const char* const one : KINDS){
            if (item_count(number(one)) > 0){
                items.push_back(number(one));
            }
        }
        co_await print_label("_WhichApricornText");
        box(1, 1, 13, 10);
        List list;
        list.x = 1;
        list.y = 2;
        list.rows = 4;
        list.right = 13;
        list.count = (int)items.size();
        list.pointer = text().address("wKurtApricornCount");
        set(list.pointer, (int)items.size());
        for (size_t c = 0; c < items.size(); c++){
            set(list.pointer + 1 + (int)c, items[c]);
        }
        set(list.pointer + 1 + (int)items.size(), 0xff);
        list.draw = [&](int entry, int x, int y){
            write(x, y, item_name(items[(size_t)entry]));
            put(x + 7, y + 1, 0xf1);
            write_number(x + 8, y + 1, item_count(items[(size_t)entry]), 2);
        };
        int button = 0;
        const int entry = co_await scroll(list, button);
        if (button != A || entry >= (int)items.size()){
            break;
        }
        const int item = items[(size_t)entry];
        co_await print_label("_HowManyShouldIMakeText");
        const int count = co_await quantity(15, 9, item_count(item), 0);
        if (count == 0){
            continue;
        }
        (void)take_item(item, count);
        set(m_at.wKurtApricornQuantity, count);
        set(m_at.wScriptVar, item);
        break;
    }
    m_cells = below;
    m_dirty = true;
}

//  The Hall of Fame, the credits, and back to the title screen.
Task<void> Game::special_HallOfFame(){
    tell("the Hall of Fame");
    co_await Frames{120};
    clear_screen();
    window_on();
    const bool before = (get(m_at.wStatusFlags) >> number("STATUSFLAGS_HALL_OF_FAME_F") & 1) != 0;
    set(m_at.wSpawnAfterChampion, number("SPAWN_LANCE"));
    set(m_at.wStatusFlags, get(m_at.wStatusFlags) | 1 << number("STATUSFLAGS_HALL_OF_FAME_F"));
    set(m_at.wHallOfFameCount, std::min(255, get(m_at.wHallOfFameCount) + 1));
    write_save();
    for (int c = 0; c < team_size(); c++){
        clear_screen();
        write(1, 2, "New Hall of Famer!");
        write(1, 14, nickname(c));
        co_await Frames{300};
    }
    clear_screen();
    write(2, 4, player_name());
    co_await Frames{300};
    clear_screen();
    write(6, 8, "CREDITS");
    for (int c = 0; c < 7000; c++){
        co_await one_frame();
        poll();
        //  (They can be left once they have been seen.)
        if (before && pressed(A)){
            break;
        }
    }
    switch_off();
}
void Game::switch_off(){
    //  As the reset at the end of the credits: the save memory stays.
    std::fill(m_ram.begin(), m_ram.end(), (uint8_t)0);
    m_kept.on_map = 0;
    m_kept.map = -1;
    m_kept.mem_script = -1;
    m_text_open = false;
    m_windows.clear();
    clear_screen();
    window_off();
}
//  After the last battle, with Red.
Task<void> Game::special_Credits(){
    tell("the last credits");
    clear_screen();
    window_on();
    write(6, 8, "CREDITS");
    co_await Frames{3000};
    m_cells.fill(-1);
    m_dirty = true;
    m_text_open = false;
    window_off();
    set(m_at.wSpawnAfterChampion, 0);
    set(m_at.wDefaultSpawnpoint, number("SPAWN_MT_SILVER"));
    set(m_at.hMapEntryMethod, number("MAPSETUP_WARP"));
    set(m_at.wMapStatus, 1);
}


//
//  Routines
//

Task<void> Game::routine_Nothing(){
    co_await one_frame();
}
Task<void> Game::routine_ShortWait(){
    co_await Frames{64};
}
Task<void> Game::routine_StartMenu(){
    co_await start_menu();
    set(m_at.hMenuReturn, m_queued_script >= 0 ? number("HMENURETURN_SCRIPT") : 0);
}
Task<void> Game::routine_SelectMenu(){
    m_queued_script = -1;
    const int item = get(m_at.wRegisteredItem);
    if (get(m_at.wWhichRegisteredItem) == 0 || item_count(item) == 0){
        open_text();
        co_await print_label("_MayRegisterItemText");
        co_await wait_button(false);
        close_text();
    }else{
        set_word(m_at.wStringBuffer2, item_name(item), 13);
        (void)co_await use_item(item);
        if (m_queued_script < 0){
            close_text();
        }
    }
    set(m_at.hMenuReturn, m_queued_script >= 0 ? number("HMENURETURN_SCRIPT") : 0);
}
Task<void> Game::routine_EnableWildEncounters(){
    set(m_at.wEnabledPlayerEvents, get(m_at.wEnabledPlayerEvents) | 1 << number("PLAYEREVENTS_WILD_ENCOUNTERS"));
    co_await one_frame();
}
Task<void> Game::routine_OverworldHatchEgg(){
    co_await hatch();
}
Task<void> Game::routine_TrainerWalkToPlayer(){
    m_moves_made = {0x3e};
    const int person = body_of(get(m_at.hLastTalked));
    if (person > 0){
        int dx = body(0, Body::X) - body(person, Body::X);
        int dy = body(0, Body::Y) - body(person, Body::Y);
        //  All but the last step.
        int steps = std::abs(dx) + std::abs(dy) - 1;
        while (steps-- > 0){
            const bool across = dx != 0;
            const int way = across ? (dx < 0 ? LEFT : RIGHT) : (dy < 0 ? UP : DOWN);
            m_moves_made.push_back((uint8_t)(0x0c + way));
            (across ? dx : dy) += (across ? dx : dy) < 0 ? 1 : -1;
        }
    }
    m_moves_made.push_back(0x47);
    co_await one_frame();
}
Task<void> Game::routine_ItemBall(){
    const int item = get(text().address("wItemBallItemID"));
    const int count = std::max(1, get(text().address("wItemBallQuantity")));
    name_item(item);
    set_buffer(0, item_name(item));
    set(m_at.wScriptVar, receive_item(item, count) ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::routine_SetMemEvent(){
    set_event(get16(text().address("wHiddenItemEvent")), true);
    co_await one_frame();
}
Task<void> Game::routine_GetPartyNickname(){
    const std::string name = nickname(std::min(get(m_at.wCurPartyMon), 5));
    set_word(m_at.wStringBuffer1, name, 11);
    set_word(m_at.wStringBuffer2, name, 11);
    set_word(m_at.wStringBuffer3, name, 11);
    co_await one_frame();
}

int Game::replaced_block(const char* table) const{
    const int block = get(block_place(player_x() + step_x(facing()), player_y() + step_y(facing())));
    const int tileset = get(m_at.wMapTileset);
    const int first = text().find(table);
    for (int c = first; c >= 0 && c < text().size() && text().line(c).word == "dbw"; c++){
        const std::vector<std::string> arguments = text().arguments(c);
        if ((int)value(arguments[0]) != tileset){
            continue;
        }
        for (int row = text().find_from(c, arguments[1]); row >= 0 && text().line(row).word == "db"; row++){
            const std::vector<std::string> own = text().arguments(row);
            if (own.size() >= 2 && (int)value(own[0]) == block){
                return (int)value(own[1]);
            }
        }
        break;
    }
    return -1;
}
bool Game::cuts(int tile) const{
    return tile == 0x12 || tile == 0x1a || tile == 0x10 || tile == 0x18 || tile == 0x14 || tile == 0x1c;
}
bool Game::dark() const{
    return map().palette == number("PALETTE_DARK") && (get(m_at.wStatusFlags) >> number("STATUSFLAGS_FLASH_F") & 1) == 0;
}
bool Game::can_escape() const{
    const int environment = map().environment;
    return (environment == number("CAVE") || environment == number("DUNGEON")) &&
        get(m_at.wDigWarpNumber) != 0 && get(m_at.wDigMapGroup) != 0 && get(m_at.wDigMapNumber) != 0;
}
int Game::facing_movement() const{
    const int person = body_at(body(0, Body::X) + step_x(facing()), body(0, Body::Y) + step_y(facing()), 0);
    if (person <= 0){
        return -1;
    }
    const int object = body(person, Body::INDEX);
    return object > 0 && object < 16 ? listed(object, Listed::MOVEMENT) : -1;
}
void Game::put_block_in_front(int block){
    if (block >= 0){
        change_block((player_x() + step_x(facing())) & ~1, (player_y() + step_y(facing())) & ~1, block);
    }
}
Task<void> Game::routine_CutDownTree(){
    put_block_in_front(replaced_block("CutTreeBlockPointers"));
    co_await Frames{40};
}
Task<void> Game::routine_DisappearWhirlpool(){
    put_block_in_front(replaced_block("WhirlpoolBlockPointers"));
    co_await Frames{40};
}
Task<void> Game::routine_CheckCutMap(){
    set(m_at.wScriptVar, cuts(facing_tile()) && replaced_block("CutTreeBlockPointers") >= 0 ? 1 : 0);
    const int member = field_move_member("CUT");
    set(m_at.wCurPartyMon, std::max(0, member));
    co_await one_frame();
}
Task<void> Game::routine_BlindingFlash(){
    set(m_at.wStatusFlags, get(m_at.wStatusFlags) | 1 << number("STATUSFLAGS_FLASH_F"));
    co_await Frames{30};
}
Task<void> Game::routine_CheckContinueWaterfall(){
    set(m_at.wScriptVar, body(0, Body::TILE) == number("COLL_WATERFALL") ? 0 : 1);
    co_await one_frame();
}
Task<void> Game::routine_SetStrengthFlag(){
    set(m_at.wBikeFlags, get(m_at.wBikeFlags) | 1);
    const int member = std::min(get(m_at.wCurPartyMon), 5);
    const int place = text().address("wStrengthSpecies");
    if (place != 0){
        set(place, get(mon(member)));
    }
    set_word(m_at.wStringBuffer2, nickname(member), 11);
    co_await one_frame();
}
Task<void> Game::routine_TryStrength(){
    const int member = field_move_member("STRENGTH");
    if (member < 0 || !badge("ENGINE_PLAINBADGE")){
        set(m_at.wScriptVar, 1);
    }else{
        set(m_at.wCurPartyMon, member);
        set(m_at.wScriptVar, (get(m_at.wBikeFlags) & 1) != 0 ? 2 : 0);
    }
    co_await one_frame();
}
Task<void> Game::routine_HasRockSmash(){
    const int member = field_move_member("ROCK_SMASH");
    set(m_at.wCurPartyMon, std::max(0, member));
    set(m_at.wScriptVar, member < 0 ? 1 : 0);
    co_await one_frame();
}
Task<void> Game::routine_CheckFacingUp(){
    set(m_at.wScriptVar, facing() == UP ? 1 : 0);
    co_await one_frame();
}
const char* Game::go_fishing(int rod){
    const int group = map().fish;
    if (group <= 0 || (size_t)group > m_data->fish_bite.size()){
        return "Script_NotEvenANibble2";
    }
    if (random(256) >= m_data->fish_bite[(size_t)group - 1]){
        return "Script_NotEvenANibble";
    }
    const std::vector<FishMon>& mons = m_data->fish[rod][(size_t)group - 1];
    const int roll = random(256);
    for (const FishMon& one : mons){
        if (roll > one.chance){
            continue;
        }
        FishMon found = one;
        if (found.species == 0){
            const size_t entry = (size_t)found.level * 2 + (time_of_day() == 2 ? 1 : 0);
            if (entry < m_data->fish_by_time.size()){
                found = m_data->fish_by_time[entry];
            }
        }
        set(m_at.wTempWildMonSpecies, found.species);
        set(m_at.wCurPartyLevel, found.level);
        set(m_at.wBattleType, number("BATTLETYPE_FISH"));
        return "Script_GotABite";
    }
    return "Script_NotEvenANibble";
}

Task<void> Game::routine_GetCurTreeFruit(){
    const int tree = get(text().address("wCurFruitTree"));
    const std::vector<int64_t> fruits = text().numbers(text().find("FruitTreeItems"));
    set(m_at.wCurFruit, tree >= 1 && (size_t)tree <= fruits.size() ? fruits[(size_t)tree - 1] : 0);
    co_await one_frame();
}
Task<void> Game::routine_TryResetFruitTrees(){
    const int bit = 1 << number("DAILYFLAGS1_ALL_FRUIT_TREES_F");
    if ((get(m_at.wDailyFlags1) & bit) == 0){
        for (int c = 0; c < (number("NUM_FRUIT_TREES") + 7) / 8; c++){
            set(text().address("wFruitTreeFlags") + c, 0);
        }
        set(m_at.wDailyFlags1, get(m_at.wDailyFlags1) | bit);
    }
    co_await one_frame();
}
Task<void> Game::routine_CheckFruitTree(){
    const int tree = get(text().address("wCurFruitTree")) - 1;
    set(m_at.wScriptVar, get(text().address("wFruitTreeFlags") + tree / 8) >> tree % 8 & 1);
    co_await one_frame();
}
Task<void> Game::routine_PickedFruitTree(){
    const int tree = get(text().address("wCurFruitTree")) - 1;
    const int place = text().address("wFruitTreeFlags") + tree / 8;
    set(place, get(place) | 1 << tree % 8);
    co_await one_frame();
}

bool Game::pick_tree_mon(const std::vector<TreeMon>& mons){
    int roll = random(100);
    for (const TreeMon& one : mons){
        roll -= one.chance;
        if (roll < 0){
            set(m_at.wTempWildMonSpecies, one.species);
            set(m_at.wCurPartyLevel, one.level);
            return true;
        }
    }
    return false;
}
Task<void> Game::routine_TreeMonEncounter(){
    set(m_at.wTempWildMonSpecies, 0);
    set(m_at.wCurPartyLevel, 0);
    set(m_at.wScriptVar, 0);
    co_await one_frame();
    const auto found = m_data->trees.find(m_kept.map);
    if (found == m_data->trees.end() || found->second == 0 || (size_t)found->second >= m_data->tree_sets[0].size()){
        co_return;
    }
    const int x = body(0, Body::X) + step_x(facing());
    const int y = body(0, Body::Y) + step_y(facing());
    const int own = (x * y + x + y) / 5 % 10;
    const int other = big(m_at.wPlayerID, 2) % 10;
    const bool rare = own == other;
    const bool good = !rare && (own - other + 10) % 10 < 5;
    if (random(10) >= (rare ? 8 : good ? 5 : 1)){
        co_return;
    }
    if (pick_tree_mon(m_data->tree_sets[rare ? 1 : 0][(size_t)found->second])){
        set(m_at.wBattleType, number("BATTLETYPE_TREE"));
        set(m_at.wScriptVar, 1);
    }
}
Task<void> Game::routine_RockMonEncounter(){
    set(m_at.wTempWildMonSpecies, 0);
    set(m_at.wCurPartyLevel, 0);
    co_await one_frame();
    const auto found = m_data->rocks.find(m_kept.map);
    if (found != m_data->rocks.end() && found->second != 0 && (size_t)found->second < m_data->tree_sets[0].size() && random(10) < 4){
        (void)pick_tree_mon(m_data->tree_sets[0][(size_t)found->second]);
    }
}
Task<void> Game::routine_SweetScentEncounter(){
    bool there = false;
    for (int c = 0; c < 200 && !there && can_meet(); c++){
        there = meet_wild();
    }
    set(m_at.wScriptVar, there ? 1 : 0);
    co_await one_frame();
}

Task<void> Game::routine_GetWhiteoutSpawn(){
    set(m_at.wDefaultSpawnpoint, std::max(0, spawn_of(get(m_at.wLastSpawnMapGroup), get(m_at.wLastSpawnMapNumber))));
    co_await one_frame();
}
Task<void> Game::routine_HalveMoney(){
    set_money(money() / 2);
    tell("whited out; " + std::to_string(money()) + " left");
    co_await one_frame();
}
Task<void> Game::routine_CheckWhitedOut(){
    const int flags = text().address("wPoisonStepPartyFlags");
    for (int c = 0; c < team_size(); c++){
        if ((get(flags + c) & 2) != 0){
            add_happiness(c, number("HAPPINESS_POISONFAINT"));
            set_word(m_at.wStringBuffer1, nickname(c), 11);
            set_word(m_at.wStringBuffer2, nickname(c), 11);
            set_word(m_at.wStringBuffer3, nickname(c), 11);
            co_await print_label("_PoisonFaintText");
        }
    }
    set(m_at.wScriptVar, able_members() > 0 ? 1 : 0);
}

Task<void> Game::routine_RingTwice(){
    window_on();
    for (int c = 0; c < 2; c++){
        box(0, 0, 19, 3);
        co_await Frames{20};
        put(1, 1, 0x62);
        write(3, 1, m_call_contact == number("PHONECONTACT_ELM") ? "PROF.ELM:" : m_call_contact == number("PHONECONTACT_MOM") ? "MOM:" :
            m_call_contact == number("PHONECONTACT_BILL") ? "BILL:" : "BIKE SHOP:");
        co_await Frames{20};
        box(0, 0, 19, 3);
        co_await Frames{20};
        put(1, 1, 0x62);
    }
    tell("the phone rings");
}
Task<void> Game::routine_HangUp(){
    co_await print_label("_PhoneClickText");
    co_await Frames{20};
    for (int c = 0; c < 3; c++){
        co_await print_label("_PhoneEllipseText");
        co_await Frames{20};
        text_box();
        co_await Frames{20};
    }
}
Task<void> Game::routine_LoadElmScript(){
    m_call_contact = number("PHONECONTACT_ELM");
    set(m_at.wCurCaller, number("PHONE_ELM"));
    m_call_script = text().find("ElmPhoneCallerScript");
    co_await one_frame();
}
Task<void> Game::routine_LoadBillScript(){
    m_call_contact = number("PHONECONTACT_BILL");
    set(m_at.wCurCaller, number("PHONE_BILL"));
    m_call_script = text().find("BillPhoneCallerScript");
    co_await one_frame();
}
Task<void> Game::routine_CheckCanUseSquirtbottle(){
    set(m_at.wScriptVar, map().constant == "ROUTE_36" && facing_movement() == number("SPRITEMOVEDATA_SUDOWOODO") ? 1 : 0);
    co_await one_frame();
}


}
}

/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens on the maps of the beginning: Pallet Town and Oak's lab,
 *  Viridian City, the first two meetings with the rival.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  What many of them do
// ---------------------------------------------------------------------------

void Game::present(const char* got, const char* item, const char* offers, const char* received, const char* no_room, const char* after, int count){
    if (event(got)){
        print(after);
        return;
    }
    print(offers);
    if (!give(item, count)){
        print(no_room);
        return;
    }
    print(received);
    set(got);
}
void Game::aide(const char* got, int kinds, const char* item, const char* after){
    if (!event(got)){
        int owned_now = 0;
        for (int b = 0; b < 19; b++){
            for (int one = ram(wPokedexOwned + b); one; one &= one - 1){
                owned_now++;
            }
        }
        ram(hOaksAideRequirement) = (uint8_t)kinds;
        ram(hOaksAideNumMonsOwned) = (uint8_t)owned_now;
        set_buffer(wOaksAideRewardItemName, item_name(c(item)));
        print("_OaksAideHiText");
        if (!yes()){
            print("_OaksAideComeBackText");
            return;
        }
        if (owned_now < kinds){
            print("_OaksAideUhOhText");
            return;
        }
        print("_OaksAideHereYouGoText");
        if (!give(item)){
            print("_OaksAideNoRoomText");
            return;
        }
        print("_OaksAideGotItemText");
        set(got);
    }
    print(after);
}

void Game::leader(const Leader& who, const std::function<void()>& won){
    const Leader the = who;
    const auto gives = [this, the, won]{
        lock();
        say(the.badge_info);
        set(the.beaten);
        if (give(the.machine)){
            say(the.received);
            set(the.got);
        }else{
            say(the.no_room);
        }
        ram(wObtainedBadges) |= (uint8_t)(1 << the.badge);
        ram(wBeatGymFlags) |= (uint8_t)(1 << the.badge);
        won();
        unlock();
    };
    if (event(who.beaten)){
        if (event(who.got)){
            print(who.after);
        }else{
            m_no_wait = true;
            then(gives);
        }
        return;
    }
    print(who.before);
    then([this, the, gives]{
        ram(wGymLeaderNo) = (uint8_t)(the.badge + 1);
        if (fight(the.opponent, the.number, the.loses)){
            gives();
        }
    });
}
void Game::guide(int badge, const std::function<void()>& before, const char* after){
    if ((ram(wBeatGymFlags) >> badge) & 1){
        print(after);
    }else{
        before();
    }
}

void Game::jessie_and_james(const Pair& who, const char* player_way){
    lock();
    say(who.first);
    bubble();
    if (*player_way){
        player_walks(player_way);
    }
    show(who.show_jessie);
    show(who.show_james);
    person_walks(c(who.jessie), who.jessie_way);
    person_walks(c(who.james), who.james_way);
    lock();
    say(who.second);
    if (!fight("OPP_ROCKET", who.number, who.loses)){
        return;
    }
    lock();
    say(who.last);
    delay(30);
    hide(who.show_jessie);
    hide(who.show_james);
    delay(30);
    set(who.beaten);
    unlock();
}

void Game::ask_nickname(int address){
    print("_DoYouWantToNicknameText");
    if (yes()){
        name_screen(address, "NICKNAME?");
    }
}
void Game::dex_page(int species){
    const Tiles before = screen_tiles();
    clear(0, 0, 19, 17);
    write(9, 2, species_name(species));
    delay(30);
    wait_for_button();
    show_tiles(before);
}


// ---------------------------------------------------------------------------
//  Pallet Town and the lab
// ---------------------------------------------------------------------------

void Game::add_scripts_pallet(){
    on_map_script("PALLET_TOWN", [this]{
        if (event("EVENT_GOT_POKEBALLS_FROM_OAK")){
            set("EVENT_PALLET_AFTER_GETTING_POKEBALLS");
        }
        if (event("EVENT_FOLLOWED_OAK_INTO_LAB")){
            if (!event("EVENT_DAISY_WALKING") && event("EVENT_GOT_TOWN_MAP") && event("EVENT_ENTERED_BLUES_HOUSE")){
                set("EVENT_DAISY_WALKING");
                hide("TOGGLE_DAISY_SITTING");
                show("TOGGLE_DAISY_WALKING");
            }
            if (event("EVENT_GOT_POKEBALLS_FROM_OAK")){
                set("EVENT_PALLET_AFTER_GETTING_POKEBALLS_2");
            }
            return;
        }
        if (ram(wYCoord) != (yellow() ? 0 : 1)){
            return;
        }
        //  Oak comes: it is not safe out there.
        lock();
        set("EVENT_OAK_APPEARED_IN_PALLET");
        say([&]{
            print("_PalletTownOakHeyWaitDontGoOutText");
            delay(10);
            bubble();
            m_no_wait = true;
        });
        const int oak = c("PALLETTOWN_OAK");
        if (yellow()){
            put_person(oak, 10, 4);
        }
        set_player_facing(FACE_DOWN);
        show("TOGGLE_PALLET_TOWN_OAK");
        face(oak, FACE_UP);
        delay(4);
        const Spot player = here();
        person_walks(oak, way_to(person_at(oak), Spot{player.x, player.y + 1}));
        face(oak, FACE_UP);
        lock();
        if (yellow()){
            say("_PalletTownOakThatWasCloseText");
            pikachu_battle();
            lock();
            say("_PalletTownOakWhewText");
            say("PalletTownOakComeWithMe");
        }else{
            say("_PalletTownOakItsUnsafeText");
        }
        //  To the lab, one behind the other.
        ram(wNPCMovementScriptPointerTableNum) = 1;
        lock();
        if (player.x > 10){
            person_walks(oak, std::string((size_t)(player.x - 10), 'L'));
            player_walks(std::string((size_t)(player.x - 10), 'L'));
        }
        if (yellow()){
            person_and_player_walk(oak, "DDDDDDLDDDDDRRRU", "DDDDDDDLDDDDDRRR");
        }else{
            person_and_player_walk(oak, "DDDDDLDDDDDRRRU", "DDDDDDLDDDDDRRR");
        }
        hide("TOGGLE_PALLET_TOWN_OAK");
        ram(wNPCMovementScriptPointerTableNum) = 0;
        ram(wPalletTownCurScript) = (uint8_t)c("SCRIPT_PALLETTOWN_DAISY");
        simulate("U");
    });
    on_text("PalletTownOakText", [this]{ print("_PalletTownOakItsUnsafeText"); });

    on_text("RedsHouse1FMomText", [this]{
        if (!bit(wStatusFlags4, "BIT_GOT_STARTER")){
            print("_RedsHouse1FMomWakeUpText");
            return;
        }
        print("_RedsHouse1FMomYouShouldRestText");
        delay(24);
        heal();
        note("Healed");
        delay(200);
        print("_RedsHouse1FMomLookingGreatText");
    });
    on_text("RedsHouse1FTVText", [this]{
        print(facing() == FACE_UP ? "_RedsHouse1FTVStandByMeMovieText" : "_RedsHouse1FTVWrongSideText");
    });
    on_map_script("BLUES_HOUSE", [this]{ set("EVENT_ENTERED_BLUES_HOUSE"); });
    on_text("BluesHouseDaisySittingText", [this]{
        if (event("EVENT_GOT_TOWN_MAP")){
            print("_BluesHouseDaisyUseMapText");
        }else if (!event("EVENT_GOT_POKEDEX")){
            print("_BluesHouseDaisyRivalAtLabText");
        }else{
            print("_BluesHouseDaisyOfferMapText");
            if (give("TOWN_MAP")){
                hide("TOGGLE_TOWN_MAP");
                print("_GotMapText");
                set("EVENT_GOT_TOWN_MAP");
            }else{
                print("_BluesHouseDaisyBagFullText");
            }
        }
    });

    // -------------------------------------------------------------- Oak's lab
    on_map_script("OAKS_LAB", [this]{ oaks_lab(); });
    on_text("OaksLabRivalText", [this]{
        print(
            !event("EVENT_FOLLOWED_OAK_INTO_LAB_2") ? "_OaksLabRivalGrampsIsntAroundText" :
            event("EVENT_GOT_STARTER") ? "_OaksLabRivalMyPokemonLooksStrongerText" :
            yellow() ? "_OaksLabRivalIllGetABetterPokemonThanYou" : "_OaksLabRivalGoAheadAndChooseText"
        );
    });
    const auto ball = [this](const char* mine, const char* his, int his_ball, const char* toggle_name, const char* question){
        return [this, mine, his, his_ball, toggle_name, question]{
            if (event("EVENT_GOT_STARTER")){
                face(c("OAKSLAB_OAK1"), FACE_DOWN);
                print("_OaksLabLastMonText");
                return;
            }
            if (!event("EVENT_OAK_ASKED_TO_CHOOSE_MON")){
                print("_OaksLabThoseArePokeBallsText");
                return;
            }
            face(c("OAKSLAB_OAK1"), FACE_DOWN);
            face(c("OAKSLAB_RIVAL"), FACE_RIGHT);
            const int species = c(mine);
            dex_page(species);
            delay(10);
            print(question);
            m_no_wait = true;
            if (!yes()){
                return;
            }
            ram(wPlayerStarter) = (uint8_t)species;
            ram(wRivalStarterTemp) = (uint8_t)c(his);
            ram(wRivalStarterBallSpriteIndex) = (uint8_t)his_ball;
            hide(toggle_name);
            print("_OaksLabMonEnergeticText");
            set_buffer(wNameBuffer, species_name(species));
            print("_OaksLabReceivedMonText");
            add_to_team(species, 5, random() * 256 + random());
            ask_nickname(wPartyMonNicks);
            set_bit(wStatusFlags4, "BIT_GOT_STARTER");
            lock();
            ram(wOaksLabCurScript) = (uint8_t)c("SCRIPT_OAKSLAB_CHOSE_STARTER_SCRIPT");
        };
    };
    if (!yellow()){
        on_text("OaksLabCharmanderPokeBallText", ball("STARTER1", "STARTER2", c("OAKSLAB_SQUIRTLE_POKE_BALL"),
            "TOGGLE_STARTER_BALL_1", "_OaksLabYouWantCharmanderText"));
        on_text("OaksLabSquirtlePokeBallText", ball("STARTER2", "STARTER3", c("OAKSLAB_BULBASAUR_POKE_BALL"),
            "TOGGLE_STARTER_BALL_2", "_OaksLabYouWantSquirtleText"));
        on_text("OaksLabBulbasaurPokeBallText", ball("STARTER3", "STARTER1", c("OAKSLAB_CHARMANDER_POKE_BALL"),
            "TOGGLE_STARTER_BALL_3", "_OaksLabYouWantBulbasaurText"));
    }else{
        on_text("OaksLabEeveePokeBallText", [this]{
            if (!event("EVENT_OAK_ASKED_TO_CHOOSE_MON")){
                print("_OaksLabThatsAPokeball");
                return;
            }
            m_no_wait = true;
            bubble();
            lock();
            ram(wOaksLabCurScript) = (uint8_t)c("SCRIPT_OAKSLAB_CHOSE_STARTER_SCRIPT");
        });
    }
    on_text("OaksLabOak1Text", [this]{
        int kinds = 0;
        for (int b = 0; b < 19; b++){
            for (int one = ram(wPokedexOwned + b); one; one &= one - 1){
                kinds++;
            }
        }
        const auto rates = [&]{
            print("_OaksLabOak1HowIsYourPokedexComingText");
            print("_DexCompletionText");
        };
        const auto see_me = [&]{ print("_OaksLabOak1ComeSeeMeSometimesText"); };
        if (event("EVENT_PALLET_AFTER_GETTING_POKEBALLS") || (kinds >= 2 && event("EVENT_GOT_POKEDEX") && !yellow())){
            rates();
        }else if (yellow() && kinds >= 2 && event("EVENT_GOT_POKEDEX")){
            rates();
        }else if (has("POKE_BALL")){
            see_me();
        }else if (event("EVENT_BEAT_ROUTE22_RIVAL_1ST_BATTLE")){
            if (event("EVENT_GOT_POKEBALLS_FROM_OAK")){
                see_me();
            }else{
                set("EVENT_GOT_POKEBALLS_FROM_OAK");
                give("POKE_BALL", 5);
                print("_OaksLabOak1ReceivedPokeballsText");
                print("_OaksLabGivePokeballsExplanationText");
            }
        }else if (event("EVENT_GOT_POKEDEX")){
            print("_OaksLabOak1PokemonAroundTheWorldText");
        }else if (event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB")){
            if (!has("OAKS_PARCEL")){
                print(yellow() ? "_OaksLabOak1YouShouldTalkToIt" : "_OaksLabOak1RaiseYourYoungPokemonText");
                return;
            }
            print("_OaksLabOak1DeliverParcelText");
            print("_OaksLabOak1ParcelThanksText");
            take("OAKS_PARCEL");
            ram(wOaksLabCurScript) = (uint8_t)c("SCRIPT_OAKSLAB_RIVAL_ARRIVES_AT_OAKS_REQUEST");
        }else if (bit(wStatusFlags4, "BIT_GOT_STARTER")){
            print("_OaksLabOak1YourPokemonCanFightText");
        }else{
            print(yellow() ? "_OaksLabOak1GoAheadItsYours" : "_OaksLabOak1WhichPokemonDoYouWantText");
        }
    });
    add_scripts_viridian();
}

//  The scenes of the lab, one after the other: wOaksLabCurScript says which is
//  next.
void Game::oaks_lab(){
    const int rival = c("OAKSLAB_RIVAL");
    const int oak = c("OAKSLAB_OAK1");
    const auto state = [&](const char* name){ ram(wOaksLabCurScript) = (uint8_t)c(name); };
    const auto is = [&](const char* name){ return ram(wOaksLabCurScript) == c(name); };

    if (is("SCRIPT_OAKSLAB_DEFAULT")){
        if (!event("EVENT_OAK_APPEARED_IN_PALLET")){
            return;
        }
        lock();
        show("TOGGLE_OAKS_LAB_OAK_2");
        set_bit(wStatusFlags4, "BIT_NO_BATTLES", false);
        person_walks(c("OAKSLAB_OAK2"), "UUU");
        hide("TOGGLE_OAKS_LAB_OAK_2");
        show("TOGGLE_OAKS_LAB_OAK_1");
        delay(3);
        face(rival, FACE_DOWN);
        face(oak, FACE_DOWN);
        lock();
        player_walks("UUUUUUUU");
        set("EVENT_FOLLOWED_OAK_INTO_LAB");
        set("EVENT_FOLLOWED_OAK_INTO_LAB_2");
        face(rival, FACE_UP);
        lock();
        tell("TEXT_OAKSLAB_RIVAL_FED_UP_WITH_WAITING");
        tell("TEXT_OAKSLAB_OAK_CHOOSE_MON");
        tell("TEXT_OAKSLAB_RIVAL_WHAT_ABOUT_ME");
        tell("TEXT_OAKSLAB_OAK_BE_PATIENT");
        set("EVENT_OAK_ASKED_TO_CHOOSE_MON");
        unlock();
        state("SCRIPT_OAKSLAB_PLAYER_DONT_GO_AWAY_SCRIPT");
        return;
    }
    if (is("SCRIPT_OAKSLAB_PLAYER_DONT_GO_AWAY_SCRIPT")){
        if (ram(wYCoord) == 6){
            face(oak, FACE_DOWN);
            face(rival, FACE_DOWN);
            tell("TEXT_OAKSLAB_OAK_DONT_GO_AWAY_YET");
            simulate("U");
        }
        return;
    }
    if (is("SCRIPT_OAKSLAB_CHOSE_STARTER_SCRIPT")){
        lock();
        if (yellow()){
            //  He is faster.
            const bool above = ram(wYCoord) == 4;
            person_walks(rival, "D");
            if (above){
                person_and_player_walk(rival, "RRR", "RR");
            }else{
                person_walks(rival, "RRR");
            }
            hide("TOGGLE_STARTER_BALL_1");
            face(rival, FACE_UP);
            ram(wRivalStarter) = (uint8_t)c("RIVAL_STARTER_JOLTEON");
            set_buffer(wNameBuffer, "EEVEE");
            lock();
            tell("TEXT_OAKSLAB_RIVAL_RECEIVED_MON");
            lock();
            player_walks(ram(wYCoord) == 4 ? "LDLLLUU" : "L");
            //  The end of the walk gives the buttons back.
            unlock();
            const int species = c("PIKACHU");
            say([&]{
                ram(wPlayerStarter) = (uint8_t)species;
                set_buffer(wNameBuffer, species_name(species));
                print("_OaksLabOakGivesText");
                print("_OaksLabReceivedText");
                add_to_team(species, 5, random() * 256 + random());
                ram(member(0) + 7) = (uint8_t)c("LIGHT_BALL_GSC");
                ask_nickname(wPartyMonNicks);
                m_no_wait = true;
            });
            set("EVENT_GOT_STARTER");
            set_bit(wStatusFlags4, "BIT_GOT_STARTER");
            unlock();
            state("SCRIPT_OAKSLAB_RIVAL_CHALLENGES_PLAYER");
            return;
        }
        const bool above = ram(wYCoord) == 4;
        const int mine = ram(wPlayerStarter);
        if (mine == c("STARTER1")){
            person_walks(rival, above ? "DDRRRU" : "DRRR");
        }else if (mine == c("STARTER2")){
            person_walks(rival, above ? "DDRRRRU" : "DRRRR");
        }else{
            person_walks(rival, "DRR");
        }
        face(rival, FACE_UP);
        lock();
        tell("TEXT_OAKSLAB_RIVAL_ILL_TAKE_THIS_ONE");
        const int his = ram(wRivalStarterBallSpriteIndex);
        hide(his == c("OAKSLAB_CHARMANDER_POKE_BALL") ? "TOGGLE_STARTER_BALL_1" :
            his == c("OAKSLAB_SQUIRTLE_POKE_BALL") ? "TOGGLE_STARTER_BALL_2" : "TOGGLE_STARTER_BALL_3");
        delay(3);
        ram(wRivalStarter) = ram(wRivalStarterTemp);
        set_buffer(wNameBuffer, species_name(ram(wRivalStarter)));
        tell("TEXT_OAKSLAB_RIVAL_RECEIVED_MON");
        set("EVENT_GOT_STARTER");
        unlock();
        state("SCRIPT_OAKSLAB_RIVAL_CHALLENGES_PLAYER");
        return;
    }
    if (is("SCRIPT_OAKSLAB_RIVAL_CHALLENGES_PLAYER")){
        if (ram(wYCoord) != 6){
            return;
        }
        face(rival, FACE_DOWN);
        set_player_facing(FACE_UP);
        lock();
        tell("TEXT_OAKSLAB_RIVAL_ILL_TAKE_YOU_ON");
        lock();
        person_walks(rival, way_to(person_at(rival), Spot{here().x, here().y - 1}, true));
        set_player_facing(FACE_UP);
        unlock();
        const Spot stands = person_at(rival);
        const int starter = ram(wRivalStarter);
        const int number = yellow() || starter == c("STARTER2") ? 1 : starter == c("STARTER3") ? 2 : 3;
        const bool won = fight("OPP_RIVAL1", number, yellow() ? "_OaksLabRivalIPickedTheWrongPokemonText" : "OaksLabRivalIPickedTheWrongPokemonText", true);
        if (yellow()){
            ram(wRivalStarter) = (uint8_t)c(won ? "RIVAL_STARTER_FLAREON" : "RIVAL_STARTER_VAPOREON");
        }
        lock();
        put_person(rival, stands.x, stands.y);
        face(rival, FACE_DOWN);
        set_player_facing(FACE_UP);
        heal();
        set("EVENT_BATTLED_RIVAL_IN_OAKS_LAB");
        delay(20);
        tell("TEXT_OAKSLAB_RIVAL_SMELL_YOU_LATER");
        lock();
        person_walks(rival, ram(wXCoord) == 4 ? "R" : "L");
        set_player_facing(ram(wXCoord) == 4 ? FACE_RIGHT : FACE_LEFT);
        person_walks(rival, "D");
        set_player_facing(FACE_DOWN);
        person_walks(rival, "DDDD");
        hide("TOGGLE_OAKS_LAB_RIVAL");
        if (yellow()){
            lock();
            set_player_facing(FACE_UP);
            tell("TEXT_OAKSLAB_PIKACHU_DISLIKES_POKEBALLS1");
            pikachu_follows(true);
            tell("TEXT_OAKSLAB_PIKACHU_DISLIKES_POKEBALLS2");
        }
        unlock();
        state("SCRIPT_OAKSLAB_NOOP");
        return;
    }
    if (is("SCRIPT_OAKSLAB_RIVAL_ARRIVES_AT_OAKS_REQUEST")){
        lock();
        tell("TEXT_OAKSLAB_RIVAL_GRAMPS");
        lock();
        //  He comes up beside the player.
        const Spot player = here();
        const int steps = player.y == 3 ? 4 : player.y == 1 ? 2 : 3;
        put_person(rival, 4, (player.y == 3 ? 11 : player.y == 1 ? 9 : 10) - 4);
        if (player.y == 2 && player.x == 4){
            put_person(rival, 5, 6);
        }
        show("TOGGLE_OAKS_LAB_RIVAL");
        person_walks(rival, std::string((size_t)steps, 'U'));
        const auto look = [&]{
            face(rival, FACE_UP);
            face(c("OAKSLAB_OAK2"), FACE_DOWN);
            lock();
        };
        look();
        tell(yellow() ? "TEXT_OAKSLAB_RIVAL_MY_POKEMON_HAS_GROWN_STRONGER" : "TEXT_OAKSLAB_RIVAL_WHAT_DID_YOU_CALL_ME_FOR");
        look();
        tell("TEXT_OAKSLAB_OAK_I_HAVE_A_REQUEST");
        look();
        tell("TEXT_OAKSLAB_OAK_MY_INVENTION_POKEDEX");
        tell("TEXT_OAKSLAB_OAK_GOT_POKEDEX");
        hide("TOGGLE_POKEDEX_1");
        hide("TOGGLE_POKEDEX_2");
        look();
        tell("TEXT_OAKSLAB_OAK_THAT_WAS_MY_DREAM");
        face(rival, FACE_RIGHT);
        tell("TEXT_OAKSLAB_RIVAL_LEAVE_IT_ALL_TO_ME");
        set("EVENT_GOT_POKEDEX");
        set("EVENT_OAK_GOT_PARCEL");
        hide("TOGGLE_LYING_OLD_MAN");
        if (yellow()){
            ram(wViridianCityCurScript) = (uint8_t)c("SCRIPT_VIRIDIANCITY_AFTER_POKEDEX");
            show("TOGGLE_OLD_MAN_2");
        }else{
            show("TOGGLE_OLD_MAN");
        }
        lock();
        person_walks(rival, std::string((size_t)steps, 'D'));
        hide("TOGGLE_OAKS_LAB_RIVAL");
        set("EVENT_1ST_ROUTE22_RIVAL_BATTLE");
        reset("EVENT_2ND_ROUTE22_RIVAL_BATTLE");
        set("EVENT_ROUTE22_RIVAL_WANTS_BATTLE");
        show("TOGGLE_ROUTE_22_RIVAL_1");
        ram(wPalletTownCurScript) = (uint8_t)c("SCRIPT_PALLETTOWN_DAISY");
        unlock();
        state("SCRIPT_OAKSLAB_NOOP");
    }
}


// ---------------------------------------------------------------------------
//  Viridian City and Route 22
// ---------------------------------------------------------------------------

void Game::add_scripts_viridian(){
    on_map_script("VIRIDIAN_CITY", [this]{
        if (!event("EVENT_VIRIDIAN_GYM_OPEN")){
            if (ram(wObtainedBadges) == 0x7f){
                set("EVENT_VIRIDIAN_GYM_OPEN");
            }else if (on(32, 8)){
                tell("TEXT_VIRIDIANCITY_GYM_LOCKED");
                simulate("D");
                return;
            }
        }
        if (!on(19, 9)){
            return;
        }
        if (!event("EVENT_GOT_POKEDEX")){
            tell("TEXT_VIRIDIANCITY_OLD_MAN_SLEEPY");
        }else if (yellow() && !event("EVENT_COMPLETED_CATCH_TRAINING") && shown("TOGGLE_OLD_MAN_2")){
            face(c("VIRIDIANCITY_OLD_MAN2"), FACE_RIGHT);
            set_player_facing(FACE_LEFT);
            tell("TEXT_VIRIDIANCITY_OLD_MAN2");
        }
    });
    on_text("ViridianCityOldManSleepyText", [this]{
        print("_ViridianCityOldManSleepyPrivatePropertyText");
        then([this]{ simulate("D"); });
    });
    on_text("ViridianCityGambler1Text", [this]{
        print(ram(wObtainedBadges) == 0x7f || event("EVENT_BEAT_VIRIDIAN_GYM_GIOVANNI")
            ? "_ViridianCityGambler1GymLeaderReturnedText" : "_ViridianCityGambler1GymAlwaysClosedText");
    });
    on_text("ViridianCityYoungster2Text", [this]{
        print("_ViridianCityYoungster2YouWantToKnowAboutText");
        print(yes() ? "ViridianCityYoungster2CaterpieAndWeedleDescriptionText" : "ViridianCityYoungster2OkThenText");
    });
    on_text("ViridianCityGirlText", [this]{
        print(event("EVENT_GOT_POKEDEX") ? "_ViridianCityGirlWhenIGoShopText" : "_ViridianCityGirlHasntHadHisCoffeeYetText");
    });
    on_text("ViridianCityFisherText", [this]{
        present("EVENT_GOT_TM42", "TM_DREAM_EATER", "ViridianCityFisherYouCanHaveThisText", "_ViridianCityFisherReceivedTM42Text",
            "_ViridianCityFisherTM42NoRoomText", "_ViridianCityFisherTM42ExplanationText");
    });
    on_text("ViridianCityOldManText", [this]{
        if (yellow()){
            print("_ViridianCityOldManWantMeToShowYouAgainText");
            if (!yes()){
                print("_ViridianCityOldManNotGoodEnoughForYouText");
                return;
            }
            print("_ViridianCityOldManWatchCloselyText");
        }else{
            print("_ViridianCityOldManHadMyCoffeeNowText");
            if (yes()){
                print("_ViridianCityOldManTimeIsMoneyText");
                return;
            }
            print("_ViridianCityOldManKnowHowToCatchPokemonText");
        }
        then([this]{
            old_man_battle(yellow() ? "RATTATA" : "WEEDLE");
            tell("TEXT_VIRIDIANCITY_OLD_MAN_YOU_NEED_TO_WEAKEN_THE_TARGET");
        });
    });
    if (yellow()){
        //  He shows it once by himself, then he goes.
        on_text("ViridianCityOldMan2Text", [this]{
            if (event("EVENT_COMPLETED_CATCH_TRAINING")){
                print("_ViridianCityOldManLosingMyTouchText");
                return;
            }
            print("_ViridianCityOldManHadMyCoffeeNowText");
            then([this]{
                lock();
                old_man_battle("RATTATA");
                set("EVENT_COMPLETED_CATCH_TRAINING");
                lock();
                say("_ViridianCityOldManYouNeedToWeakenTheTargetText");
                lock();
                person_walks(c("VIRIDIANCITY_OLD_MAN2"), ram(wXCoord) == 19 ? "DDDDDD" : "RDDDDDD");
                hide("TOGGLE_OLD_MAN_2");
                ram(wViridianCityCurScript) = (uint8_t)c("SCRIPT_VIRIDIANCITY_POST_CATCH_TRAINING");
                unlock();
            });
        });
    }

    on_map_script("VIRIDIAN_MART", [this]{
        set_little(wCurMapTextPtr, m_source.at(event("EVENT_OAK_GOT_PARCEL") ? "ViridianMart_TextPointers2" : "ViridianMart_TextPointers"));
        if (!event("EVENT_GOT_OAKS_PARCEL") && !event("EVENT_OAK_GOT_PARCEL")){
            lock();
            tell("TEXT_VIRIDIANMART_CLERK_YOU_CAME_FROM_PALLET_TOWN");
            player_walks("UUL");
            lock();
            tell("TEXT_VIRIDIANMART_CLERK_PARCEL_QUEST");
            give("OAKS_PARCEL");
            set("EVENT_GOT_OAKS_PARCEL");
            unlock();
        }
        if (yellow() && event("EVENT_COMPLETED_CATCH_TRAINING") && !event("EVENT_SPAWNED_OLD_MAN_1")){
            set("EVENT_SPAWNED_OLD_MAN_1");
            hide("TOGGLE_OLD_MAN_2");
            show("TOGGLE_OLD_MAN_1");
        }
    });
    on_text("Route1Youngster1Text", [this]{
        if (event("EVENT_GOT_POTION_SAMPLE")){
            print("_Route1Youngster1AlsoGotPokeballsText");
            return;
        }
        set("EVENT_GOT_POTION_SAMPLE");
        print("_Route1Youngster1MartSampleText");
        print(give("POTION") ? "_Route1Youngster1GotPotionText" : "_Route1Youngster1NoRoomText");
    });

    on_map_script("ROUTE_22", [this]{
        if (!event("EVENT_ROUTE22_RIVAL_WANTS_BATTLE") || !coords("Route22DefaultScript.Route22RivalBattleCoords")){
            return;
        }
        const bool first = event("EVENT_1ST_ROUTE22_RIVAL_BATTLE");
        if (!first && !event("EVENT_2ND_ROUTE22_RIVAL_BATTLE")){
            return;
        }
        const bool above = ram(wYCoord) == 4;
        const int rival = c(first ? "ROUTE22_RIVAL1" : "ROUTE22_RIVAL2");
        lock();
        bubble();
        person_walks(rival, above ? "RRRR" : "RRR");
        const auto look = [&]{
            face(rival, above ? FACE_UP : FACE_RIGHT);
            set_player_facing(above ? FACE_DOWN : FACE_LEFT);
        };
        look();
        unlock();
        tell(first ? "TEXT_ROUTE22_RIVAL1" : "TEXT_ROUTE22_RIVAL2");
        const Spot stands = person_at(rival);
        const int starter = ram(wRivalStarter);
        const int number = yellow() ? (first ? 2 : starter + 7) :
            (first ? 4 : 10) + (starter == c("STARTER2") ? 0 : starter == c("STARTER3") ? 1 : 2);
        if (!fight(first ? "OPP_RIVAL1" : "OPP_RIVAL2", number, first ? "Route22Rival1DefeatedText" : "Route22Rival2DefeatedText")){
            return;
        }
        if (yellow() && first && ram(wRivalStarter) == c("RIVAL_STARTER_FLAREON")){
            ram(wRivalStarter) = (uint8_t)c("RIVAL_STARTER_JOLTEON");
        }
        put_person(rival, stands.x, stands.y);
        look();
        lock();
        set(first ? "EVENT_BEAT_ROUTE22_RIVAL_1ST_BATTLE" : "EVENT_BEAT_ROUTE22_RIVAL_2ND_BATTLE");
        tell(first ? "TEXT_ROUTE22_RIVAL1" : "TEXT_ROUTE22_RIVAL2");
        lock();
        if (first){
            person_walks(rival, above ? "RRDDDDD" : "URRRDDDDDD");
        }else{
            person_walks(rival, above ? "LLLL" : "LLL");
        }
        hide(first ? "TOGGLE_ROUTE_22_RIVAL_1" : "TOGGLE_ROUTE_22_RIVAL_2");
        reset(first ? "EVENT_1ST_ROUTE22_RIVAL_BATTLE" : "EVENT_2ND_ROUTE22_RIVAL_BATTLE");
        reset("EVENT_ROUTE22_RIVAL_WANTS_BATTLE");
        unlock();
    });
    on_text("Route22Rival1Text", [this]{
        print(event("EVENT_BEAT_ROUTE22_RIVAL_1ST_BATTLE") ? "Route22RivalAfterBattleText1" : "Route22RivalBeforeBattleText1");
    });
    on_text("Route22Rival2Text", [this]{
        print(event("EVENT_BEAT_ROUTE22_RIVAL_2ND_BATTLE") ? "Route22RivalAfterBattleText2" : "Route22RivalBeforeBattleText2");
    });
}


}
}

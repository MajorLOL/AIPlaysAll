/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What happens on the maps from Pewter City to Cerulean City: Brock, the
 *  fossils of Mt. Moon, the rival at the bridge, Bill, Misty, the bicycle.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  Pewter City and Mt. Moon
// ---------------------------------------------------------------------------

void Game::add_scripts_pewter(){
    on_text("Route2GateOaksAideText", [this]{ aide("EVENT_GOT_HM05", 10, "HM_FLASH", "_Route2GateOaksAideFlashExplanationText"); });

    on_map_script("PEWTER_CITY", [this]{
        ram(wMuseum1FCurScript) = 0;
        reset("EVENT_BOUGHT_MUSEUM_TICKET");
        if (!event("EVENT_BEAT_BROCK") && coords("PewterCityPlayerLeavingEastCoords")){
            lock();
            tell("TEXT_PEWTERCITY_YOUNGSTER");
        }
    });
    //  Two who show the way: with the player behind them.
    const auto shows = [this](const char* who, const std::string& first, const std::string& way, const std::string& his, const char* says, Spot from, const std::string& leaves){
        const int person = c(who);
        const Spot stood = person_at(person);
        ram(wNPCMovementScriptPointerTableNum) = 2;
        lock();
        player_walks(first);
        lock();
        person_and_player_walk(person, his, " " + way);
        ram(wNPCMovementScriptPointerTableNum) = 0;
        lock();
        say(says);
        lock();
        put_person(person, from.x, from.y);
        person_walks(person, leaves);
        put_person(person, stood.x, stood.y);
        unlock();
    };
    on_text("PewterCityYoungsterText", [this, shows]{
        print("_PewterCityYoungsterYoureATrainerFollowMeText");
        then([this, shows]{
            const Spot player = here();
            const std::string first =
                player.x == 34 ? "RDDL" : player.x == 35 ? "LRDL" : player.x == 36 ? "        LDL" :
                player.y == 18 ? "        LLL" : "LULL";
            shows("PEWTERCITY_YOUNGSTER", first,
                std::string(15, 'L') + "UUUUU" + std::string(11, 'L') + "DDDDDRR",
                "DD" + std::string(15, 'L') + "UUUUU" + std::string(11, 'L') + "DDDDDRRR",
                "_PewterCityYoungsterGoTakeOnBrockText", Spot{12, 18}, "RRRRR");
        });
    });
    on_text("PewterCitySuperNerd1Text", [this, shows]{
        print("_PewterCitySuperNerd1DidYouCheckOutMuseumText");
        if (yes()){
            print("_PewterCitySuperNerd1WerentThoseFossilsAmazingText");
            return;
        }
        print("_PewterCitySuperNerd1YouHaveToGoText");
        then([this, shows]{
            const Spot player = here();
            const std::string first = player.y == 18 ? "UU" : player.y == 16 ? "LR" : player.x == 26 ? "RU" : "LU";
            shows("PEWTERCITY_SUPER_NERD1", first,
                "UUUUUU" + std::string(13, 'L') + "UUU",
                "UUUUUU" + std::string(13, 'L') + "UUUL",
                "_PewterCitySuperNerd1ItsRightHereText", Spot{13, 8}, "DDDD");
        });
    });
    on_text("PewterCitySuperNerd2Text", [this]{
        print("_PewterCitySuperNerd2DoYouKnowWhatImDoingText");
        print(yes() ? "_PewterCitySuperNerd2ThatsRightText" : "_PewterCitySuperNerd2ImSprayingRepelText");
    });

    on_text("PewterGymBrockText", [this]{
        leader(Leader{
            "OPP_BROCK", 1, 0, "EVENT_BEAT_BROCK", "EVENT_GOT_TM34", "TM_BIDE", "_PewterGymBrockPreBattleText",
            "_PewterGymBrockReceivedBoulderBadgeText", "_PewterGymBrockWaitTakeThisText", "_PewterGymReceivedTM34Text", "_PewterGymTM34NoRoomText",
            "_PewterGymBrockPostBattleAdviceText"
        }, [this]{
            hide("TOGGLE_GYM_GUY");
            hide("TOGGLE_ROUTE_22_RIVAL_1");
            reset("EVENT_1ST_ROUTE22_RIVAL_BATTLE");
            reset("EVENT_ROUTE22_RIVAL_WANTS_BATTLE");
            set("EVENT_BEAT_PEWTER_GYM_TRAINER_0");
        });
    });
    on_text("PewterGymGuideText", [this]{
        guide(0, [this]{
            print("_PewterGymGuidePreAdviceText");
            print(yes() ? "_PewterGymGuideBeginAdviceText" : "_PewterGymGuideFreeServiceText");
            print("_PewterGymGuideAdviceText");
        }, "_PewterGymGuidePostBattleText");
    });

    on_map_script("MUSEUM_1F", [this]{
        if (ram(wMuseum1FCurScript) == 0 && (on(9, 4) || on(10, 4))){
            tell("TEXT_MUSEUM1F_SCIENTIST1");
        }
    });
    on_text("Museum1FScientist1Text", [this]{
        if (on(13, 4) || on(12, 3)){
            print("_Museum1FScientist1DoYouKnowWhatAmberIsText");
            print(yes() ? "_Museum1FScientist1TheresALabSomewhereText" : "_Museum1FScientist1AmberIsFossilizedTreeSapText");
            return;
        }
        if (event("EVENT_BOUGHT_MUSEUM_TICKET")){
            print("_Museum1FScientist1TakePlentyOfTimeText");
            return;
        }
        if (ram(wYCoord) != 4){
            print("_Museum1FScientist1GoToOtherSideText");
            return;
        }
        money_box();
        print("_Museum1FScientist1WouldYouLikeToComeInText");
        if (yes()){
            if (pay(50)){
                money_box();
                print("_Museum1FScientist1ThankYouText");
                set("EVENT_BOUGHT_MUSEUM_TICKET");
                ram(wMuseum1FCurScript) = 1;
                return;
            }
            print("_Museum1FScientist1DontHaveEnoughMoneyText");
        }
        print("_Museum1FScientist1ComeAgainText");
        then([this]{ simulate("D"); });
    });
    on_text("Museum1FScientist2Text", [this]{
        const bool had = event("EVENT_GOT_OLD_AMBER");
        present("EVENT_GOT_OLD_AMBER", "OLD_AMBER", "_Museum1FScientist2TakeThisToAPokemonLabText", "_Museum1FScientist2ReceivedOldAmberText",
            "_Museum1FScientist2YouDontHaveSpaceText", "_Museum1FScientist2GetTheOldAmberCheckText");
        if (!had && event("EVENT_GOT_OLD_AMBER")){
            hide("TOGGLE_OLD_AMBER");
        }
    });

    // ----------------------------------------------------------------- Mt. Moon
    on_text(yellow() ? "MtMoonPokecenterMagikarpSalesmanText" : "MtMoonPokecenterMagikarpSalesmanText", [this]{
        if (event("EVENT_BOUGHT_MAGIKARP")){
            print("_MtMoonPokecenterMagikarpSalesmanNoRefundsText");
            return;
        }
        print("_MtMoonPokecenterMagikarpSalesmanIGotADealText");
        money_box();
        if (!yes()){
            print("_MtMoonPokecenterMagikarpSalesmanNoText");
        }else if (money() < 500){
            print("_MtMoonPokecenterMagikarpSalesmanNoMoneyText");
        }else if (give_mon("MAGIKARP", 5)){
            pay(500);
            money_box();
            set("EVENT_BOUGHT_MAGIKARP");
        }
    });
    on_map_script("MT_MOON_B2F", [this]{
        const bool beaten = event("EVENT_BEAT_MT_MOON_EXIT_SUPER_NERD");
        const bool has_one = event("EVENT_GOT_DOME_FOSSIL") || event("EVENT_GOT_HELIX_FOSSIL");
        const Spot place = here();
        set_bit(wStatusFlags4, "BIT_NO_BATTLES", beaten && place.x >= 11 && place.x <= 14 && place.y >= 5 && place.y <= 8);
        if (yellow() && !event("EVENT_BEAT_MT_MOON_3_JESSIE_JAMES") && on(3, 5)){
            jessie_and_james(Pair{
                "MTMOONB2F_JESSIE", "MTMOONB2F_JAMES", "TOGGLE_MT_MOON_B2F_JESSIE", "TOGGLE_MT_MOON_B2F_JAMES", "LLLLLL", "LLLLL", 0x2a,
                "_MtMoonJessieJamesText1", "_MtMoonJessieJamesText2", "_MtMoonJessieJamesText3", "_MtMoonJessieJamesText4", "EVENT_BEAT_MT_MOON_3_JESSIE_JAMES"
            }, "U");
            return;
        }
        if (has_one){
            no_trainers();
        }else if (!beaten && on(13, 8)){
            tell("TEXT_MTMOONB2F_SUPER_NERD");
        }
    });
    on_text("MtMoonB2FSuperNerdText", [this]{
        if (event("EVENT_BEAT_MT_MOON_EXIT_SUPER_NERD")){
            print(event("EVENT_GOT_DOME_FOSSIL") || event("EVENT_GOT_HELIX_FOSSIL")
                ? "_MtMoonB2FSuperNerdTheresAPokemonLabText" : "_MtMoonB2fSuperNerdEachTakeOneText");
            return;
        }
        print("_MtMoonB2FSuperNerdTheyreBothMineText");
        then([this]{
            const int nerd = c("MTMOONB2F_SUPER_NERD");
            fight_person(nerd, "_MtMoonB2FSuperNerdOkIllShareText");
            set("EVENT_BEAT_MT_MOON_EXIT_SUPER_NERD");
        });
    });
    const auto fossil = [this](const char* item, const char* got, const char* its, const char* other, const char* question){
        return [this, item, got, its, other, question]{
            m_no_wait = true;
            print(question);
            if (!yes()){
                return;
            }
            if (!give(item)){
                print("_MtMoonB2FYouHaveNoRoomText");
                wait_for_button();
                return;
            }
            print("_MtMoonB2FReceivedFossilText");
            wait_for_button();
            hide(its);
            set(got);
            then([this, other]{
                const int nerd = c("MTMOONB2F_SUPER_NERD");
                lock();
                person_walks(nerd, coords("MtMoonB2FPlayerNearDomeFossilCoords") ? "RU" : "U");
                lock();
                say("_MtMoonB2FSuperNerdThenThisIsMineText");
                hide(other);
                unlock();
            });
        };
    };
    on_text("MtMoonB2FDomeFossilText", fossil("DOME_FOSSIL", "EVENT_GOT_DOME_FOSSIL",
        "TOGGLE_MT_MOON_B2F_FOSSIL_1", "TOGGLE_MT_MOON_B2F_FOSSIL_2", "_MtMoonB2FDomeFossilYouWantText"));
    on_text("MtMoonB2FHelixFossilText", fossil("HELIX_FOSSIL", "EVENT_GOT_HELIX_FOSSIL",
        "TOGGLE_MT_MOON_B2F_FOSSIL_2", "TOGGLE_MT_MOON_B2F_FOSSIL_1", "_MtMoonB2FHelixFossilYouWantText"));
}


// ---------------------------------------------------------------------------
//  Cerulean City and the way to Bill
// ---------------------------------------------------------------------------

void Game::add_scripts_cerulean(){
    on_map_script("CERULEAN_CITY", [this]{
        if (!event("EVENT_BEAT_CERULEAN_ROCKET_THIEF")){
            const int place = coords("CeruleanCityCoords1");
            if (place){
                set_player_facing(place == 1 ? FACE_DOWN : FACE_UP);
                face(c("CERULEANCITY_ROCKET"), place == 1 ? FACE_UP : FACE_DOWN);
                tell("TEXT_CERULEANCITY_ROCKET");
                return;
            }
        }
        if (event("EVENT_BEAT_CERULEAN_RIVAL") || !coords("CeruleanCityCoords2")){
            return;
        }
        const int rival = c("CERULEANCITY_RIVAL");
        lock();
        if (ram(wXCoord) != 20){
            put_person(rival, 21, person_at(rival).y);
        }
        show("TOGGLE_CERULEAN_RIVAL");
        person_walks(rival, "DDD");
        unlock();
        tell("TEXT_CERULEANCITY_RIVAL");
        const Spot stands = person_at(rival);
        const int starter = ram(wRivalStarter);
        const int number = yellow() ? 3 : starter == c("STARTER2") ? 7 : starter == c("STARTER3") ? 8 : 9;
        if (!fight("OPP_RIVAL1", number, "_CeruleanCityRivalDefeatedText")){
            hide("TOGGLE_CERULEAN_RIVAL");
            return;
        }
        put_person(rival, stands.x, stands.y);
        face(rival, FACE_DOWN);
        lock();
        set("EVENT_BEAT_CERULEAN_RIVAL");
        tell("TEXT_CERULEANCITY_RIVAL");
        lock();
        person_walks(rival, ram(wXCoord) == 20 ? "RDDDDDD" : "LDDDDDD");
        hide("TOGGLE_CERULEAN_RIVAL");
        unlock();
    });
    on_text("CeruleanCityRivalText", [this]{
        print(event("EVENT_BEAT_CERULEAN_RIVAL") ? "_CeruleanCityRivalIWentToBillsText" : "_CeruleanCityRivalPreBattleText");
    });
    const std::function<void()> gives_back = [this]{
        print("_CeruleanCityRocketIllReturnTheTMText");
        if (!give("TM_DIG")){
            print("_CeruleanCityRocketTM28NoRoomText");
            return;
        }
        print("_CeruleanCityRocketReceivedTM28Text");
        m_no_wait = true;
        delay(30);
        show("TOGGLE_CERULEAN_GUARD_1");
        hide("TOGGLE_CERULEAN_GUARD_2");
        hide("TOGGLE_CERULEAN_ROCKET");
        delay(30);
    };
    on_text("CeruleanCityRocketText", [this, gives_back]{
        if (event("EVENT_BEAT_CERULEAN_ROCKET_THIEF")){
            gives_back();
            return;
        }
        print("_CeruleanCityRocketText");
        then([this]{
            const int thief = c("CERULEANCITY_ROCKET");
            fight_person(thief, "_CeruleanCityRocketIGiveUpText");
            lock();
            set("EVENT_BEAT_CERULEAN_ROCKET_THIEF");
            tell("TEXT_CERULEANCITY_ROCKET");
            unlock();
        });
    });
    on_text("CeruleanTrashedHouseFishingGuruText", [this]{
        print(has("TM_DIG") ? "_CeruleanTrashedHouseFishingGuruWhatsLostIsLostText" : "_CeruleanTrashedHouseFishingGuruTheyStoleATMText");
    });
    on_text("CeruleanBadgeHouseMiddleAgedManText", [this]{
        print("_CeruleanBadgeHouseMiddleAgedManText");
        print("_CeruleanBadgeHouseMiddleAgedManVisitAnyTimeText");
    });
    on_text("CeruleanGymMistyText", [this]{
        leader(Leader{
            "OPP_MISTY", 1, 1, "EVENT_BEAT_MISTY", "EVENT_GOT_TM11", "TM_BUBBLEBEAM", "_CeruleanGymMistyPreBattleText",
            "_CeruleanGymMistyReceivedCascadeBadgeText", "_CeruleanGymMistyCascadeBadgeInfoText", "_CeruleanGymMistyReceivedTM11Text",
            "_CeruleanGymMistyTM11NoRoomText", "_CeruleanGymMistyTM11ExplanationText"
        }, [this]{
            set("EVENT_BEAT_CERULEAN_GYM_TRAINER_0");
            set("EVENT_BEAT_CERULEAN_GYM_TRAINER_1");
        });
    });
    on_text("CeruleanGymGymGuideText", [this]{
        print(event("EVENT_BEAT_MISTY") ? "_CeruleanGymGymGuideBeatMistyText" : "_CeruleanGymGymGuideChampInMakingText");
    });

    // ------------------------------------------------- The bridge, and Bill
    on_map_script("ROUTE_24", [this]{
        if (event("EVENT_GOT_NUGGET") || !on(10, 15)){
            return;
        }
        tell("TEXT_ROUTE24_COOLTRAINER_M1");
        if (event("EVENT_NUGGET_REWARD_AVAILABLE")){
            reset("EVENT_NUGGET_REWARD_AVAILABLE");
            simulate("D");
        }
    });
    on_text("Route24CooltrainerM1Text", [this]{
        reset("EVENT_NUGGET_REWARD_AVAILABLE");
        if (event("EVENT_GOT_NUGGET")){
            print("_Route24CooltrainerM1YouCouldBecomeATopLeaderText");
            return;
        }
        print("_Route24CooltrainerM1YouBeatOurContestText");
        if (!give("NUGGET")){
            print("_Route24CooltrainerM1NoRoomText");
            set("EVENT_NUGGET_REWARD_AVAILABLE");
            return;
        }
        set("EVENT_GOT_NUGGET");
        print("_Route24CooltrainerM1ReceivedNuggetText");
        print("_Route24CooltrainerM1JoinTeamRocketText");
        then([this]{
            const int man = c("ROUTE24_COOLTRAINER_M1");
            fight_person(man, "_Route24CooltrainerM1DefeatedText");
            lock();
            set("EVENT_BEAT_ROUTE24_ROCKET");
            tell("TEXT_ROUTE24_COOLTRAINER_M1");
            unlock();
        });
    });
    if (yellow()){
        on_text("Route24CooltrainerM4Text", [this]{
            if (event("EVENT_GOT_CHARMANDER_ON_ROUTE_24")){
                print("_Route24DamianText4");
                return;
            }
            print("_Route24DamianText1");
            if (!yes()){
                print("_Route24DamianText3");
                return;
            }
            if (give_mon("CHARMANDER", 10)){
                print("_Route24DamianText2");
                set("EVENT_GOT_CHARMANDER_ON_ROUTE_24");
            }
        });
        //  She gives it to somebody whose PIKACHU is happy.
        on_text("CeruleanMelaniesHouseMelanieText", [this]{
            m_no_wait = true;
            if (event("EVENT_GOT_BULBASAUR_IN_CERULEAN")){
                print("_MelanieText4");
                wait_for_button();
                return;
            }
            print("_MelanieText1");
            wait_for_button();
            if (ram(wPikachuHappiness) < 147){
                return;
            }
            print("_MelanieText2");
            if (!yes()){
                print("_MelanieText5");
                wait_for_button();
                return;
            }
            if (give_mon("BULBASAUR", 10)){
                print("_MelanieText3");
                wait_for_button();
                hide("TOGGLE_CERULEAN_BULBASAUR");
                set("EVENT_GOT_BULBASAUR_IN_CERULEAN");
            }
        });
    }
    on_map_script("ROUTE_25", [this]{
        if (!just_loaded_again() || event("EVENT_LEFT_BILLS_HOUSE_AFTER_HELPING")){
            return;
        }
        if (yellow()){
            ram(wBillsHouseCurScript) = 0;
        }
        if (!event("EVENT_MET_BILL_2")){
            reset("EVENT_BILL_SAID_USE_CELL_SEPARATOR");
            show("TOGGLE_BILL_POKEMON");
        }else if (event("EVENT_GOT_SS_TICKET")){
            set("EVENT_LEFT_BILLS_HOUSE_AFTER_HELPING");
            hide("TOGGLE_NUGGET_BRIDGE_GUY");
            hide("TOGGLE_BILL_1");
            show("TOGGLE_BILL_2");
        }
    });
    on_text("BillsHouseBillPokemonText", [this]{
        print("_BillsHouseBillImNotAPokemonText");
        if (!yes()){
            print("_BillsHouseBillNoYouGottaHelpText");
        }
        print("_BillsHouseBillUseSeparationSystemText");
        then([this]{
            lock();
            person_walks(c("BILLSHOUSE_BILL_POKEMON"), facing() == FACE_DOWN ? "RUULU" : "UUU");
            hide("TOGGLE_BILL_POKEMON");
            set("EVENT_BILL_SAID_USE_CELL_SEPARATOR");
            unlock();
        });
    });
    on_text("BillsHouseBillSSTicketText", [this]{
        if (!event("EVENT_GOT_SS_TICKET")){
            print("_BillsHouseBillThankYouText");
            if (!give("S_S_TICKET")){
                print("_SSTicketNoRoomText");
                return;
            }
            print("_SSTicketReceivedText");
            set("EVENT_GOT_SS_TICKET");
            show("TOGGLE_CERULEAN_GUARD_1");
            hide("TOGGLE_CERULEAN_GUARD_2");
        }
        print("_BillsHouseBillWhyDontYouGoInsteadOfMeText");
    });
    on_hidden("BillsHousePC", [this]{
        if (facing() != FACE_UP){
            return;
        }
        if (event("EVENT_LEFT_BILLS_HOUSE_AFTER_HELPING")){
            say("_BillsHousePokemonListText1");
            return;
        }
        if (event("EVENT_USED_CELL_SEPARATOR_ON_BILL") || !event("EVENT_BILL_SAID_USE_CELL_SEPARATOR")){
            say("_BillsHouseMonitorText");
            return;
        }
        say([&]{
            print("_BillsHouseInitiatedText");
            m_no_wait = true;
        });
        lock();
        delay(300);
        set("EVENT_USED_CELL_SEPARATOR_ON_BILL");
        const int bill = c("BILLSHOUSE_BILL1");
        put_person(bill, 1, 2);
        show("TOGGLE_BILL_1");
        delay(8);
        person_walks(bill, "DRRRD");
        set("EVENT_MET_BILL_2");
        set("EVENT_MET_BILL");
        if (yellow()){
            player_walks("RRR");
            set_player_facing(FACE_UP);
            face(bill, FACE_DOWN);
            unlock();
            tell("TEXT_BILLSHOUSE_BILL_SS_TICKET");
        }
        unlock();
    });

    on_text("BikeShopClerkText", [this]{
        if (event("EVENT_GOT_BICYCLE")){
            print("_BikeShopClerkHowDoYouLikeYourBicycleText");
            return;
        }
        if (has("BIKE_VOUCHER")){
            print("_BikeShopClerkOhThatsAVoucherText");
            if (!give("BICYCLE")){
                print("_BikeShopBagFullText");
                return;
            }
            take("BIKE_VOUCHER");
            set("EVENT_GOT_BICYCLE");
            print("_BikeShopExchangedVoucherText");
            return;
        }
        print("_BikeShopClerkWelcomeText");
        frame_box(0, 0, 16, 5);
        write(2, 2, "BICYCLE");
        write(2, 4, "CANCEL");
        tile(8, 3, 0xf0);
        write(9, 3, "1000000");
        print("_BikeShopClerkDoYouLikeItText");
        menu_at(1, 2, 1, 0, KEY_A | KEY_B);
        const int keys = menu();
        if (!(keys & KEY_B) && ram(wCurrentMenuItem) == 0){
            print("_BikeShopCantAffordText");
        }
        print("_BikeShopComeAgainText");
    });
    on_text("BikeShopYoungsterText", [this]{
        print(event("EVENT_GOT_BICYCLE") ? "_BikeShopYoungsterCoolBikeText" : "_BikeShopYoungsterTheseBikesAreExpensiveText");
    });
}


}
}

/*  Game Boy Story Generator: what gen2_check plays on the model of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Orders for Model_Gen2_Check.cpp (Model_Gen2_CheckParts.h has the list of
 *  words). Not a story to play by: a MEW of level 70 is given early, so that a
 *  part fails for what the model or the program does, not for a weak team.
 *
 */

#include <vector>
#include "Model_Gen2_CheckParts.h"

namespace GBStoryGen{
namespace Gen2{



const std::vector<Part>& places(){
    static const std::vector<Part> PARTS = {
        {"a new game and the options", "CGS",
            "new; shows PLAYERS_HOUSE_2F; options; put ROUTE_31 14 8; asks go ROUTE_31 20 8; choose NO"},
        {"SAVE, reset, CONTINUE", "CGS",
            "mon CYNDAQUIL 12; item POTION 3; money 500; put VIOLET_CITY 31 27; save; reset; load; shows VIOLET_CITY; "
            "shows CYNDAQUIL L12; shows POTION*3; shows money 3500"},
        {"SAVE over an older saved game", "CGS",
            "mon CYNDAQUIL 12; put VIOLET_CITY 31 27; save; go VIOLET_CITY 28 27; save; reset; load; shows at (28, 27)"},
        {"a mart: buying and selling", "CGS",
            "mon CYNDAQUIL 12; put VIOLET_MART 3 6; run shop what=buy item=POTION count=5; shows POTION*5; shows money 1500; "
            "run shop what=sell item=POTION count=2; shows POTION*3; shows money 1800"},
        {"a mart: more than the money is worth", "CGS",
            "mon CYNDAQUIL 12; put VIOLET_MART 3 6; fails run shop what=buy item=POTION count=50; shows money 3000; "
            "go VIOLET_CITY"},
        {"a wild battle, won, and the Pokemon Center", "CGS",
            "mon CYNDAQUIL 12; put ROUTE_31 14 8; wild ROUTE_31 16 13; win; heal; shows VIOLET_POKECENTER_1F; said healed"},
        {"a wild battle, run away from", "CGS",
            "mon CYNDAQUIL 12; put ROUTE_31 14 8; wild ROUTE_31 16 13; flee; shows ROUTE_31"},
        {"a catch", "CGS",
            "mon CYNDAQUIL 12; item POKE_BALL 30; put ROUTE_31 14 8; wild ROUTE_31 16 13; catch POKe BALL; said was caught"},
        {"a catch with a full team goes to the box", "CGS",
            "mon CYNDAQUIL 12; mon PIDGEY 5; mon PIDGEY 5; mon PIDGEY 5; mon PIDGEY 5; mon PIDGEY 5; item MASTER_BALL 1; "
            "put ROUTE_31 14 8; wild ROUTE_31 16 13; catch MASTER BALL; said was caught; lacks MASTER BALL"},
        {"a trainer who sees the player", "C",
            "mon CYNDAQUIL 30; put ROUTE_30 5 9; go ROUTE_30 1 9; is EVENT_BEAT_BUG_CATCHER_DON"},
        {"a trainer who turns around", "GS",
            "mon CYNDAQUIL 30; put ROUTE_30 5 9; person 4; is EVENT_BEAT_BUG_CATCHER_DON"},
        {"a lost battle: half of the money, the last Pokemon Center", "CGS",
            "mon MAGIKARP 2; put VIOLET_CITY 31 27; run heal; go VIOLET_CITY; put SILVER_CAVE_ROOM_1 9 32; "
            "wild SILVER_CAVE_ROOM_1 9 32; win; shows VIOLET_CITY; shows money 1500"},
        {"CUT: the tree, HM01 with a move to forget", "CGS",
            "badge 2; mon MEW 70; item HM_CUT 1; run item what=teach item=HM01 on=MEW forget=METRONOME; shows CUT 30; "
            "put ILEX_FOREST 8 24; talk 8 25 YES; go ILEX_FOREST 8 27"},
        {"CUT without the badge", "CGS",
            "mon MEW 70; item HM_CUT 1; run item what=teach item=HM01 on=MEW forget=METRONOME; put ILEX_FOREST 8 24; "
            "fails go ILEX_FOREST 8 27"},
        {"HEADBUTT at a tree", "CGS",
            "mon MEW 70; item TM_HEADBUTT 1; run item what=teach item=TM02 on=MEW forget=METRONOME; put ILEX_FOREST 8 28; "
            "talk 9 28 YES; said HEADBUTT"},
        {"ROCK SMASH", "C",
            "mon MEW 70; item TM_ROCK_SMASH 1; run item what=teach item=TM08 on=MEW forget=METRONOME; put ROUTE_40 6 11; "
            "talk 6 9 YES; go ROUTE_40 6 9"},
        {"ROCK SMASH", "GS",
            "mon MEW 70; item TM_ROCK_SMASH 1; run item what=teach item=TM08 on=MEW forget=METRONOME; put ROUTE_40 12 10; "
            "talk 12 8 YES; go ROUTE_40 12 8"},
        {"FLASH in a dark cave", "CGS",
            "badge 1; mon MEW 70; item HM_FLASH 1; run item what=teach item=HM05 on=MEW forget=METRONOME; "
            "put DARK_CAVE_VIOLET_ENTRANCE 3 13; run field_move move=flash; said was used"},
        {"SURF, and out of the water again", "CGS",
            "badge 4; mon MEW 70; item HM_SURF 1; run item what=teach item=HM03 on=MEW forget=METRONOME; put ROUTE_40 9 11; "
            "go ROUTE_40 9 20; shows at (9, 20); go ROUTE_40 9 11"},
        {"WHIRLPOOL", "CGS",
            "badge 4; badge 7; mon MEW 70; item HM_SURF 1; item HM_WHIRLPOOL 1; "
            "run item what=teach item=HM03 on=MEW forget=METRONOME; run item what=teach item=HM06 on=MEW forget=MEGA_PUNCH; "
            "put DRAGONS_DEN_B1F 20 4; strong; go DRAGONS_DEN_B1F 34 19"},
        {"WATERFALL", "CGS",
            "badge 4; badge 8; mon MEW 70; item HM_SURF 1; item HM_WATERFALL 1; "
            "run item what=teach item=HM03 on=MEW forget=METRONOME; run item what=teach item=HM07 on=MEW forget=MEGA_PUNCH; "
            "put ROUTE_27 26 6; strong; go ROUTE_27 38 6"},
        {"FLY and the town map", "CGS",
            "badge 6; mon MEW 70; item HM_FLY 1; run item what=teach item=HM02 on=MEW forget=METRONOME; "
            "event ENGINE_FLYPOINT_VIOLET; event ENGINE_FLYPOINT_AZALEA; put NEW_BARK_TOWN 10 8; "
            "run field_move move=fly to=AZALEA_TOWN; shows AZALEA_TOWN; run field_move move=fly to=VIOLET_CITY; shows VIOLET_CITY"},
        {"FLY to a town not visited yet", "CGS",
            "badge 6; mon MEW 70; item HM_FLY 1; run item what=teach item=HM02 on=MEW forget=METRONOME; "
            "event ENGINE_FLYPOINT_VIOLET; put NEW_BARK_TOWN 10 8; fails run field_move move=fly to=AZALEA_TOWN; "
            "go NEW_BARK_TOWN 12 8"},
        {"ESCAPE ROPE", "CGS",
            "mon CYNDAQUIL 40; item ESCAPE_ROPE 1; put ROUTE_32 6 78; go UNION_CAVE_1F; run item what=use item=ESCAPE_ROPE; "
            "shows ROUTE_32; lacks ESCAPE ROPE"},
        {"REPEL", "CGS",
            "mon CYNDAQUIL 40; item REPEL 1; put ROUTE_31 14 8; run item what=use item=REPEL; quiet ROUTE_31 16 13"},
        {"things of every pocket", "CGS",
            "mon CYNDAQUIL 40; item BICYCLE 1; item POTION 2; item POKE_BALL 3; item TM_ROCK_SMASH 1; item RARE_CANDY 2; "
            "put ROUTE_31 14 8; run item what=use item=BICYCLE; go ROUTE_31 20 8; run item what=toss item=POKE_BALL count=1; "
            "shows BALL*2; run item what=use item=RARE_CANDY on=CYNDAQUIL; run item what=teach item=TM08 on=QUILAVA forget=EMBER; "
            "run item what=use item=BICYCLE"},
        {"a level by RARE CANDY: evolution", "CGS",
            "mon CATERPIE 6; item RARE_CANDY 1; put ROUTE_31 14 8; run item what=use item=RARE_CANDY on=CATERPIE; "
            "shows METAPOD L7"},
        {"a stone: evolution", "CGS",
            "mon VULPIX 20; item FIRE_STONE 1; put ROUTE_31 14 8; run item what=use item=FIRE_STONE on=VULPIX; shows NINETALES"},
        {"a new move for an old one", "CGS",
            "mon SCYTHER 23; item RARE_CANDY 1; put ROUTE_31 14 8; run item what=use item=RARE_CANDY on=SCYTHER forget=LEER; "
            "shows AGILITY; lacks LEER"},
        {"a held BERRY is eaten in the battle", "CGS",
            "mon CYNDAQUIL 12; item BERRY 1; put ROUTE_31 14 8; run item what=give item=BERRY on=CYNDAQUIL; lacks BERRY*1; "
            "run item what=take on=CYNDAQUIL; shows BERRY*1"},
        {"a fruit tree, once a day", "CGS",
            "mon CYNDAQUIL 40; put VIOLET_CITY 14 27; talk 14 29; shows PRZCUREBERRY*1; talk 14 29; shows PRZCUREBERRY*1; "
            "clock 1440; wait 2; talk 14 29; shows PRZCUREBERRY*2"},
        {"a ball on the ground and a hidden thing", "C",
            "mon CYNDAQUIL 40; put ILEX_FOREST 23 14; talk 22 14; shows SUPER POTION*1; put VIOLET_CITY 34 10; "
            "go VIOLET_CITY 35 6; talk 35 5; shows RARE CANDY*1"},
        {"a ball on the ground and a hidden thing", "GS",
            "mon CYNDAQUIL 40; put ILEX_FOREST 17 8; talk 17 7; shows SUPER POTION*1; put VIOLET_CITY 34 10; go VIOLET_CITY 35 6; "
            "talk 35 5; shows RARE CANDY*1"},
        {"day and night", "CGS",
            "mon CYNDAQUIL 40; put ROUTE_31 14 8; clock 720; shows 22:; wild ROUTE_31 16 13; win; clock 720; shows 10:"},
        {"Lugia in the Whirl Islands", "C",
            "item SILVER_WING 1; badge 4; mon MEW 70; item HM_SURF 1; run item what=teach item=HM03 on=MEW forget=METRONOME; "
            "put WHIRL_ISLAND_LUGIA_CHAMBER 9 12; person 1; is EVENT_FOUGHT_LUGIA"},
        {"Ho-Oh on the Tin Tower", "C",
            "item RAINBOW_WING 1; event EVENT_TIN_TOWER_1F_WISE_TRIO_2; mon MEW 70; put TIN_TOWER_ROOF 9 12; person 1; "
            "is EVENT_FOUGHT_HO_OH"},
        {"Lugia, caught", "S",
            "item SILVER_WING 1; item MASTER_BALL 1; badge 4; mon MEW 70; item HM_SURF 1; "
            "run item what=teach item=HM03 on=MEW forget=METRONOME; put WHIRL_ISLAND_LUGIA_CHAMBER 9 12; meets person 1; "
            "catch MASTER BALL; said was caught; shows LUGIA L40"},
        {"Ho-Oh, caught", "G",
            "item RAINBOW_WING 1; item MASTER_BALL 1; mon MEW 70; put TIN_TOWER_ROOF 9 12; meets person 1; catch MASTER BALL; "
            "said was caught; shows HO-OH L40"},
        {"down the Cycling Road and up again", "CGS",
            "mon MEW 70; item BICYCLE 1; put ROUTE_16 9 7; strong; go ROUTE_17; go ROUTE_18; go ROUTE_16; shows ROUTE_16"},
    };
    return PARTS;
}


const std::vector<Part>& whole_game(){
    static const std::vector<Part> PARTS = {
        {"title, clock, name, Mom", "CGS",
            "new; asks go NEW_BARK_TOWN; choose YES; choose NO; choose YES; go NEW_BARK_TOWN; options"},
        {"the first Pokemon", "C",
            "asks go ELMS_LAB; choose YES; asks talk 7 3; choose YES; go NEW_BARK_TOWN"},
        {"the first Pokemon", "GS",
            "go ELMS_LAB; asks talk 7 3; choose YES; go NEW_BARK_TOWN"},
        {"Mr. Pokemon, the rival, back to Elm", "CGS",
            "go MR_POKEMONS_HOUSE; talk 3 5; go CHERRYGROVE_CITY 33 6; go ROUTE_29; go NEW_BARK_TOWN; go ELMS_LAB"},
        {"the name of the rival, the MYSTERY EGG, Violet City", "CGS",
            "mon MEW 70; strong; asks talk 5 2; run type_name name=ZACK; talk 5 2; talk 5 2; go NEW_BARK_TOWN; go ROUTE_29; "
            "asks go CHERRYGROVE_CITY; choose YES; go CHERRYGROVE_CITY; go ROUTE_30; asks go ROUTE_31; choose NO; go VIOLET_CITY"},
        {"Falkner's gym", "CGS",
            "go VIOLET_GYM; talk 5 1; go VIOLET_CITY; go VIOLET_POKECENTER_1F"},
        {"Togepi's egg, the Slowpoke Well, Bugsy's gym", "CGS",
            "person 5 YES; go ROUTE_32; asks go ROUTE_33; choose NO; go AZALEA_TOWN; go KURTS_HOUSE; talk 3 2; go AZALEA_TOWN; "
            "go SLOWPOKE_WELL_B1F; go SLOWPOKE_WELL_B1F 7 5; person 2; go AZALEA_TOWN; go KURTS_HOUSE; talk 3 2; go AZALEA_TOWN; "
            "go AZALEA_GYM; talk 5 7; go AZALEA_TOWN; go ILEX_FOREST"},
        {"Farfetch'd in Ilex Forest, HM01, Whitney's gym and her crying", "C",
            "person 1; go ILEX_FOREST 15 24; person 1; go ILEX_FOREST 15 28; person 1; go ILEX_FOREST 11 35; person 1; person 1; "
            "person 2; person 3; run item what=teach item=HM01 on=MEW forget=METRONOME; go ROUTE_34; go GOLDENROD_CITY; "
            "go GOLDENROD_GYM; talk 8 3; talk 8 3; go GOLDENROD_GYM 2 16; talk 8 3"},
        {"Farfetch'd in Ilex Forest, HM01, Whitney's gym and her crying", "GS",
            "person 1; go ILEX_FOREST 15 24; talk 15 25; go ILEX_FOREST 15 28; talk 15 29; go ILEX_FOREST 11 35; talk 10 35; "
            "person 11; person 12; run item what=teach item=HM01 on=MEW forget=METRONOME; go ROUTE_34; go GOLDENROD_CITY; "
            "go GOLDENROD_GYM; talk 8 3; talk 8 3; go GOLDENROD_GYM 2 16; talk 8 3"},
        {"bicycle, Radio Card quiz, SQUIRTBOTTLE", "C",
            "go GOLDENROD_CITY; go GOLDENROD_BIKE_SHOP; talk 7 2 YES; go GOLDENROD_CITY; go RADIO_TOWER_1F; "
            "talk 12 6 YES YES YES NO YES NO; go GOLDENROD_CITY; go ROUTE_35; go ROUTE_36; person 8; go ROUTE_35; "
            "go GOLDENROD_CITY; go GOLDENROD_FLOWER_SHOP; person 2; talk 2 4; go GOLDENROD_CITY; go ROUTE_36"},
        {"bicycle, Radio Card quiz, SQUIRTBOTTLE", "GS",
            "go GOLDENROD_CITY; go GOLDENROD_BIKE_SHOP; talk 7 2 YES; go GOLDENROD_CITY; go RADIO_TOWER_1F; "
            "talk 12 6 YES YES YES NO YES NO; go GOLDENROD_CITY; go ROUTE_35; go ROUTE_36; go ROUTE_35; go GOLDENROD_CITY; "
            "go GOLDENROD_FLOWER_SHOP; person 2; talk 2 4; go GOLDENROD_CITY; go ROUTE_36"},
        {"Sudowoodo, Ecruteak, the rival in the Burned Tower", "C",
            "go ROUTE_36 35 10; person 3 YES; person 5; go ROUTE_37; go ECRUTEAK_CITY; go BURNED_TOWER_1F; person 2; "
            "scene BURNED_TOWER_1F 10 9"},
        {"Sudowoodo, Ecruteak, the rival in the Burned Tower", "GS",
            "go ROUTE_36 35 10; person 3 YES; person 5; run item what=teach item=TM08 on=MEW forget=ANCIENTPOWER; go ROUTE_37; "
            "go ECRUTEAK_CITY; go BURNED_TOWER_1F"},
        {"the three beasts, HM03, Morty's gym with its floor, Olivine", "C",
            "go BURNED_TOWER_B1F 10 6; person 9; go ECRUTEAK_CITY; go DANCE_THEATER; person 1; person 2; person 3; person 4; "
            "person 5; person 6; run item what=teach item=HM03 on=CROCONAW forget=RAGE; go ECRUTEAK_CITY; go ECRUTEAK_GYM; "
            "person 1; go ECRUTEAK_CITY; go ROUTE_38; go ROUTE_39; go OLIVINE_CITY"},
        {"the three beasts, HM03, Morty's gym with its floor, Olivine", "GS",
            "go BURNED_TOWER_B1F 9 5; person 8; go ECRUTEAK_CITY; go DANCE_THEATER; person 1; person 2; person 3; person 4; "
            "person 5; person 6; run item what=teach item=HM03 on=CROCONAW forget=RAGE; go ECRUTEAK_CITY; go ECRUTEAK_GYM; "
            "person 1; go ECRUTEAK_CITY; go ROUTE_38; go ROUTE_39; go OLIVINE_CITY"},
        {"HM04, the lighthouse, over the sea to Cianwood", "CGS",
            "go OLIVINE_CAFE; person 1; run item what=teach item=HM04 on=FERALIGATR forget=LEER; go OLIVINE_CITY; "
            "go OLIVINE_LIGHTHOUSE_6F; person 1; go OLIVINE_CITY; go ROUTE_40; go ROUTE_41; go CIANWOOD_CITY; "
            "go CIANWOOD_PHARMACY; person 1; go CIANWOOD_CITY; go CIANWOOD_GYM"},
        {"Chuck's boulders, HM02 and FLY, the SECRETPOTION, Jasmine", "C",
            "go CIANWOOD_GYM 3 8; run field_move move=Strength direction=up; go CIANWOOD_GYM 5 8; "
            "run field_move move=Strength direction=up; go CIANWOOD_GYM 3 7; run field_move move=Strength direction=right; "
            "person 1; go CIANWOOD_CITY; person 10; run item what=teach item=HM02 on=MEW forget=ANCIENTPOWER; "
            "go CIANWOOD_CITY 11 16; run field_move move=fly to=OLIVINE_CITY; go OLIVINE_LIGHTHOUSE_6F; person 1 YES; "
            "go OLIVINE_CITY; go OLIVINE_GYM; person 1"},
        {"Chuck's boulders, HM02 and FLY, the SECRETPOTION, Jasmine", "GS",
            "go CIANWOOD_GYM 3 8; run field_move move=Strength direction=up; go CIANWOOD_GYM 5 8; "
            "run field_move move=Strength direction=up; go CIANWOOD_GYM 3 7; run field_move move=Strength direction=right; "
            "person 1; go CIANWOOD_CITY; person 10; run item what=teach item=HM02 on=MEW forget=ROCK_SMASH; "
            "go CIANWOOD_CITY 11 16; run field_move move=fly to=OLIVINE_CITY; go OLIVINE_LIGHTHOUSE_6F; person 1 YES; "
            "go OLIVINE_CITY; go OLIVINE_GYM; person 1"},
        {"the red Gyarados at the Lake of Rage, Lance", "CGS",
            "go MAHOGANY_TOWN 11 8; go LAKE_OF_RAGE 21 29; mon MEW 70; go LAKE_OF_RAGE 18 23; person 9; go LAKE_OF_RAGE 21 29; "
            "person 1 YES; go MAHOGANY_MART_1F"},
        {"Team Rocket's hideout with its passwords and generator, HM06, Pryce", "CGS",
            "go TEAM_ROCKET_BASE_B2F; go TEAM_ROCKET_BASE_B3F; person 4; person 4; person 5; person 5; talk 10 9; talk 10 9; "
            "go TEAM_ROCKET_BASE_B3F 10 7; person 3; go TEAM_ROCKET_BASE_B2F 14 13; talk 14 12; scene TEAM_ROCKET_BASE_B2F 14 11; "
            "person 5; person 6; person 7; go MAHOGANY_TOWN; go MAHOGANY_GYM; person 1"},
        {"the Radio Tower, the Underground's doors, the director", "CGS",
            "go ROUTE_44; go GOLDENROD_CITY; go RADIO_TOWER_3F; go RADIO_TOWER_5F 0 3; go GOLDENROD_CITY; "
            "go GOLDENROD_UNDERGROUND; talk 18 6; go GOLDENROD_UNDERGROUND_SWITCH_ROOM_ENTRANCES 22 4; talk 2 1 YES; "
            "talk 10 1 YES; talk 16 1 YES; go GOLDENROD_UNDERGROUND_WAREHOUSE; person 4; go GOLDENROD_DEPT_STORE_B1F; "
            "go GOLDENROD_DEPT_STORE_ELEVATOR; run elevator floor=1F; go GOLDENROD_CITY; go RADIO_TOWER_3F; talk 14 2; "
            "go RADIO_TOWER_5F; scene RADIO_TOWER_5F 16 5"},
        {"the Ice Path: HM07 and four boulders", "C",
            "go ROUTE_44; go ICE_PATH_1F; person 1; go ICE_PATH_B1F 3 14; push ICE_PATH_B1F 8 9 right 1; "
            "push ICE_PATH_B1F 9 9 down 3; push ICE_PATH_B1F 9 12 up 1; push ICE_PATH_B1F 9 11 left 5; "
            "push ICE_PATH_B1F 4 11 down 1; push ICE_PATH_B1F 4 12 right 1; push ICE_PATH_B1F 11 7 up 2; "
            "push ICE_PATH_B1F 11 5 left 1; push ICE_PATH_B1F 10 5 up 4; push ICE_PATH_B1F 10 1 right 1; "
            "push ICE_PATH_B1F 11 1 down 1; push ICE_PATH_B1F 7 8 left 2; push ICE_PATH_B1F 5 8 up 2; go ICE_PATH_B1F 9 14; "
            "go ICE_PATH_B1F 17 14; go ICE_PATH_B1F 13 12; go ICE_PATH_B1F 11 7; go ICE_PATH_B1F 10 1; "
            "push ICE_PATH_B1F 5 6 left 1; push ICE_PATH_B1F 4 6 down 1; push ICE_PATH_B1F 17 7 right 1; "
            "push ICE_PATH_B1F 18 7 down 5; push ICE_PATH_B1F 18 12 left 3; push ICE_PATH_B1F 15 12 down 1; "
            "push ICE_PATH_B1F 15 13 left 3; go ICE_PATH_B2F_MAHOGANY_SIDE; go ICE_PATH_B3F; go BLACKTHORN_CITY"},
        {"the Ice Path: HM07 and four boulders", "GS",
            "go ROUTE_44; go ICE_PATH_1F; person 1; go ICE_PATH_B1F 3 14; push ICE_PATH_B1F 8 9 right 1; "
            "push ICE_PATH_B1F 9 9 down 6; push ICE_PATH_B1F 9 15 left 3; push ICE_PATH_B1F 6 15 up 1; "
            "push ICE_PATH_B1F 6 14 left 1; push ICE_PATH_B1F 5 14 up 2; push ICE_PATH_B1F 11 7 up 2; "
            "push ICE_PATH_B1F 11 5 left 1; push ICE_PATH_B1F 10 5 up 3; push ICE_PATH_B1F 10 2 right 1; "
            "push ICE_PATH_B1F 7 8 left 1; push ICE_PATH_B1F 6 8 up 5; push ICE_PATH_B1F 6 3 left 2; push ICE_PATH_B1F 4 3 down 4; "
            "push ICE_PATH_B1F 17 7 left 1; push ICE_PATH_B1F 16 7 down 4; push ICE_PATH_B1F 16 11 right 1; "
            "push ICE_PATH_B1F 17 11 down 2; push ICE_PATH_B1F 17 13 left 5; go ICE_PATH_B2F_MAHOGANY_SIDE; go ICE_PATH_B3F; "
            "go BLACKTHORN_CITY"},
        {"Clair's gym and its boulders", "CGS",
            "go BLACKTHORN_GYM_2F; run item what=teach item=HM06 on=FERALIGATR forget=WATER_GUN; "
            "run item what=teach item=HM07 on=MEW forget=MEGA_PUNCH; push BLACKTHORN_GYM_2F 3 3 up 2; "
            "push BLACKTHORN_GYM_2F 2 3 down 2; push BLACKTHORN_GYM_2F 8 14 down 3; push BLACKTHORN_GYM_2F 6 16 up 9; "
            "push BLACKTHORN_GYM_2F 6 7 right 2; push BLACKTHORN_GYM_2F 6 1 right 3; push BLACKTHORN_GYM_2F 8 2 down 1; "
            "go BLACKTHORN_GYM_1F; person 1; go BLACKTHORN_CITY"},
        {"the elder's five questions in the Dragon's Den", "C",
            "go DRAGONS_DEN_B1F; go DRAGONS_DEN_B1F 19 30; asks go DRAGON_SHRINE; choose PAL|STRATEGY; asks run talk; "
            "choose ANYBODY|LOVE|BOTH; run talk; go BLACKTHORN_CITY"},
        {"the DRAGON FANG in the Dragon's Den", "GS",
            "go DRAGONS_DEN_B1F; person 1; go BLACKTHORN_CITY"},
        {"the CLEAR BELL and Suicune in the Tin Tower", "C",
            "go ECRUTEAK_CITY; go ECRUTEAK_TIN_TOWER_ENTRANCE 5 7; talk 5 6; go WISE_TRIOS_ROOM; person 6; go ECRUTEAK_CITY; "
            "go TIN_TOWER_1F"},
        {"the MASTER BALL", "CGS",
            "go NEW_BARK_TOWN; go ELMS_LAB; person 1"},
        {"Ho-Oh on the Tin Tower", "G",
            "go ECRUTEAK_CITY; go TIN_TOWER_1F; go TIN_TOWER_ROOF; person 1"},
        {"Lugia in the Whirl Islands", "S",
            "go ROUTE_41; go WHIRL_ISLAND_B2F; go WHIRL_ISLAND_LUGIA_CHAMBER; person 1"},
        {"Tohjo Falls, Victory Road and the rival", "CGS",
            "go ROUTE_27; go ROUTE_26; go VICTORY_ROAD; scene VICTORY_ROAD 13 8; go INDIGO_PLATEAU_POKECENTER_1F"},
        {"the Elite Four and the closing doors", "CGS",
            "run heal; go WILLS_ROOM; person 1; go KOGAS_ROOM; person 1; go BRUNOS_ROOM; person 1; go KARENS_ROOM; person 1; "
            "go LANCES_ROOM"},
        {"the Champion, the Hall of Fame, the title screen, the S.S. TICKET", "CGS",
            "scene LANCES_ROOM 4 5; wait 2; load; go NEW_BARK_TOWN; go ELMS_LAB; person 1"},
        {"the S.S. Aqua and the lost girl", "CGS",
            "go OLIVINE_CITY; go OLIVINE_PORT 7 14; go OLIVINE_PORT 7 15; choose YES; scene FAST_SHIP_1F 25 6; "
            "go FAST_SHIP_B1F 30 7; talk 30 6; go FAST_SHIP_CABINS_NNW_NNE_NE 3 26; person 5; go FAST_SHIP_B1F 30 7; talk 30 6; "
            "go FAST_SHIP_CABINS_SE_SSE_CAPTAINS_CABIN 2 32; person 4; go FAST_SHIP_1F; person 1; go VERMILION_CITY"},
        {"Lt. Surge and Sabrina", "CGS",
            "go VERMILION_GYM; person 1; go SAFFRON_CITY; go SAFFRON_GYM; person 1"},
        {"the machine part of the Power Plant, Misty", "CGS",
            "go CERULEAN_CITY; go ROUTE_10_NORTH; go POWER_PLANT 5 12; person 6; go CERULEAN_CITY; go CERULEAN_GYM; go ROUTE_24; "
            "person 1; go CERULEAN_GYM; talk 3 8; go POWER_PLANT; person 6; go ROUTE_25 42 6; go CERULEAN_GYM; person 2"},
        {"the EXPN CARD, Erika", "CGS",
            "go LAVENDER_TOWN; go LAV_RADIO_TOWER_1F; person 4; go CELADON_GYM; person 1"},
        {"Snorlax, Diglett's Cave, Brock", "CGS",
            "go VERMILION_CITY 34 10; run field_move move=radio to=POKE_FLUTE; person 5; go VERMILION_CITY; go DIGLETTS_CAVE; "
            "go PEWTER_CITY; go PEWTER_GYM; person 1"},
        {"Blaine, Janine, Blue, Oak's word", "CGS",
            "go VIRIDIAN_CITY; go PALLET_TOWN; go CINNABAR_ISLAND; person 1; go ROUTE_20; go SEAFOAM_GYM; person 1; "
            "go FUCHSIA_CITY; go FUCHSIA_GYM; person 1; go VIRIDIAN_CITY; go VIRIDIAN_GYM; person 1; go PALLET_TOWN; go OAKS_LAB; "
            "person 1"},
        {"Mt. Silver and Red", "CGS",
            "mon MEWTWO 100; mon LUGIA 100; go ROUTE_22; go VICTORY_ROAD_GATE; go ROUTE_28; go SILVER_CAVE_OUTSIDE; "
            "go SILVER_CAVE_ROOM_1; go SILVER_CAVE_ROOM_3; person 1"},
    };
    return PARTS;
}


}
}

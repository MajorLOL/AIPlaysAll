/*  AIPlaysAll Auto Story of the DS games: where Diamond and Pearl keep their things
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The numbers of Pokemon Diamond and Pearl (US), revision 5: the one that the
 *  decompilation pret/pokediamond builds. Other revisions are not known, so they
 *  are refused. What isn't named here is the same as in Platinum.
 *
 *  Where the numbers come from:
 *  - Every address of a function, a table or a variable stands as a label in the
 *    decompilation (or in an older state of it); none was counted or guessed.
 *    Nearly all of them are only numbers there. Which one is which was found by
 *    MATCHING the code with that of Platinum, where they have names: the same
 *    instructions, the same calls, the same steps. So the address is sure, and
 *    its meaning as sure as the match. "(name)" marks the few that the
 *    decompilation names itself.
 *  - A place in a structure was read from the code of such a function.
 *
 *  Pearl has the same addresses as Diamond, but for overlay 6. Both versions of
 *  the files that differ were measured, and the overlays that don't differ (of
 *  which there are sums in the decompilation) use the same addresses in both.
 *
 */

#include <array>
#include "DsStory_Memory.h"
#include "DsStory_Memory_Layout.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{

constexpr uint32_t ANY = ApplicationEntry::ANY_OVERLAY;
constexpr uint32_t NOT_THERE = Gen4Layout::NOT_THERE;

//  In overlay 6 Pearl has three instructions or numbers more than Diamond. All
//  that is used here lies behind the last one of them, at 0x0223B6A4.
constexpr uint32_t PEARL_OVERLAY_6 = 12;


constexpr ApplicationEntry APPLICATIONS[] = {
    //  From the main program, whatever overlay it takes along.
    {0x020377F0, ANY, Scene::BATTLE},
    {0x0206F3FC, ANY, Scene::PARTY_MENU},
    {0x02079C7C, ANY, Scene::SUMMARY},
    {0x020772E8, ANY, Scene::NAMING},
    {0x020857F8, ANY, Scene::MAIL},
    {0x02086084, ANY, Scene::EGG_HATCH},

    {0x021D74E0, 52, Scene::LOADING},
    {0x021D7528, 52, Scene::LOADING},
    {0x021D757C, 52, Scene::LOADING},
    {0x021D8D10, 63, Scene::OPENING},
    {0x021D74E0, 63, Scene::TITLE},
    {0x0222E48C, 83, Scene::MAIN_MENU},
    {0x021D74E0, 59, Scene::ROWAN_INTRO},
    {0x021D9868, 59, Scene::ROWAN_INTRO_TV},

    {0x021E6BA0, 75, Scene::BAG},
    {0x021D74E0, 60, Scene::OPTIONS},
    {0x021D74E0, 57, Scene::TRAINER_CARD},
    {0x021D74E0, 16, Scene::POKEDEX},
    {0x021D74E0, 67, Scene::JOURNAL},
    {0x021D74E0, 66, Scene::TOWN_MAP},
    {0x021D74E0, 14, Scene::PC_BOXES},      //  (name)
    {0x021D74E0, 64, Scene::CHOOSE_STARTER},
    {0x021D74E0, 76, Scene::MOVE_TUTOR},
    {0x0222D5C0, 69, Scene::HALL_OF_FAME},
    {0x021D74E0, 84, Scene::CREDITS},
    {0x021D74E0, 78, Scene::CUTSCENE},      //  boats
    {0x02237E40, 81, Scene::CUTSCENE},      //  a trade
};

//  "overlay_6": how much further all of that overlay is.
constexpr auto field_tasks(uint32_t overlay_6){
    return std::to_array<FieldTaskEntry>({
        {0x02038D48, FieldTask::SCRIPT},
        {0x020352E4, FieldTask::START_MENU},
        {0x020464B8, FieldTask::APPLICATION},
        {0x0223D4AC + overlay_6, FieldTask::SHOP},
        {0x0208A258, FieldTask::SHOP},          //  selling: the bag on top of the shop
        {0x02038AB0, FieldTask::SHOP},

        {0x02048D34, FieldTask::MAP_CHANGE},
        {0x02048DAC, FieldTask::MAP_CHANGE},
        {0x02048EDC, FieldTask::MAP_CHANGE},
        {0x02049038, FieldTask::MAP_CHANGE},
        {0x020490F0, FieldTask::MAP_CHANGE},
        {0x020491C4, FieldTask::MAP_CHANGE},
        {0x02049304, FieldTask::MAP_CHANGE},
        {0x02049394, FieldTask::MAP_CHANGE},
        {0x020493A4, FieldTask::MAP_CHANGE},
        {0x020493E8, FieldTask::MAP_CHANGE},
        {0x02049430, FieldTask::MAP_CHANGE},
        {0x02049474, FieldTask::MAP_CHANGE},
        {0x020494CC, FieldTask::MAP_CHANGE},
        {0x02049584, FieldTask::MAP_CHANGE},
        {0x020495C8, FieldTask::MAP_CHANGE},
        {0x0204961C, FieldTask::MAP_CHANGE},
        {0x02049658, FieldTask::MAP_CHANGE},
        {0x02049844, FieldTask::MAP_CHANGE},
        {0x02049ACC, FieldTask::MAP_CHANGE},
        {0x02049F10, FieldTask::MAP_CHANGE},
        {0x0204AF24, FieldTask::MAP_CHANGE},    //  the fades and waits in between
        {0x0204AF6C, FieldTask::MAP_CHANGE},
        {0x0204AFB4, FieldTask::MAP_CHANGE},    //  (name)
        {0x0204B050, FieldTask::MAP_CHANGE},
        {0x0204B0A0, FieldTask::MAP_CHANGE},

        {0x0204AEA8, FieldTask::ENCOUNTER},
        {0x0204653C, FieldTask::ENCOUNTER},     //  (name, and the next five)
        {0x020465F8, FieldTask::ENCOUNTER},
        {0x02046A88, FieldTask::ENCOUNTER},
        {0x02046C1C, FieldTask::ENCOUNTER},
        {0x02046E8C, FieldTask::ENCOUNTER},
        {0x02047004, FieldTask::ENCOUNTER},

        {0x0204837C, FieldTask::BLACK_OUT},     //  (name, and the next two)
        {0x02048498, FieldTask::BLACK_OUT},
        {0x02048214, FieldTask::BLACK_OUT},     //  its text on the black screen
        {0x020484F8, FieldTask::GAME_COMPLETE},

        {0x021E6484, FieldTask::FIELD_MOVE},    //  Surf
        {0x021E67C0, FieldTask::FIELD_MOVE},    //  stuck in deep mud
        {0x021E69FC, FieldTask::FIELD_MOVE},    //  Rock Climb
        {0x021E6C30, FieldTask::FIELD_MOVE},    //  Waterfall
        {0x021F5C70, FieldTask::FIELD_MOVE},    //  fishing
        {0x0205D264, FieldTask::BICYCLE},
        {0x0224C720 + overlay_6, FieldTask::ESCAPE},
        {0x0224CAAC + overlay_6, FieldTask::ESCAPE},    //  Dig (name)
        {0x0224CB54 + overlay_6, FieldTask::ESCAPE},    //  Teleport (name)
        {0x0224C2F4 + overlay_6, FieldTask::HEALING},
        {0x0205DC38, FieldTask::APPLICATION},   //  the registered item
        {0x0205D904, FieldTask::ITEM_MESSAGE},
    });
}
constexpr auto DIAMOND_FIELD_TASKS = field_tasks(0);
constexpr auto PEARL_FIELD_TASKS = field_tasks(PEARL_OVERLAY_6);

constexpr ScriptWaitEntry SCRIPT_WAITS[] = {
    {0x0203A2F0, ScriptWait::PRINTING},
    {0x0203DE38, ScriptWait::PRINTING},
    {0x0203A46C, ScriptWait::BUTTON},
    {0x0203A4E0, ScriptWait::BUTTON_OR_PAD},
    {0x0203A570, ScriptWait::BUTTON_OR_PAD},
    {0x0203A4AC, ScriptWait::TIMER_OR_BUTTON},
    {0x0203AB00, ScriptWait::YES_NO},
    {0x0203AD2C, ScriptWait::MENU},
    {0x0203A8A0, ScriptWait::SIGNPOST},
    {0x0203A94C, ScriptWait::SIGNPOST},
    {0x0203AA0C, ScriptWait::SIGNPOST},
    {0x0203B158, ScriptWait::MOVEMENT},     //  (name)
    {0x0203B218, ScriptWait::MOVEMENT},
    {0x0203C9F8, ScriptWait::MOVEMENT},     //  a Pokemon uses its move in the field
    {0x0203BE9C, ScriptWait::MOVEMENT},     //  a picture of a Pokemon
    {0x020399E8, ScriptWait::TIMER},        //  (name)
    {0x02041464, ScriptWait::SOUND},
    {0x020415CC, ScriptWait::SOUND},
    {0x02041540, ScriptWait::SOUND},
    {0x02041598, ScriptWait::SOUND},
    {0x0203C71C, ScriptWait::FADE},
    {0x0203BC04, ScriptWait::APPLICATION_EXIT},
    {0x0203BB90, ScriptWait::APPLICATION_EXIT},
    {0x0203BBBC, ScriptWait::APPLICATION_EXIT},
    {0x02039CC8, ScriptWait::SUB_CONTEXT},
};

constexpr BagActionEntry BAG_ACTIONS[] = {
    {0x021E8E1C, BagAction::USE},
    {0x021E943C, BagAction::CHECK_TAG},
    {0x021E945C, BagAction::CONFIRM},
    {0x021E947C, BagAction::THROW_AWAY},
    {0x021E97A8, BagAction::REGISTER},
    {0x021E97E4, BagAction::DESELECT},
    {0x021E9818, BagAction::GIVE},
};

//  In the order of the game's own table at 0x020F9CAC.
constexpr PartyActionEntry PARTY_ACTIONS[] = {
    {0x02074480, PartyAction::SWITCH},
    {0x020750C4, PartyAction::SUMMARY},
    {0x02073DF4, PartyAction::ITEM},
    {0x02073EB8, PartyAction::GIVE},
    {0x02073EEC, PartyAction::TAKE},
    {0x020740AC, PartyAction::MAIL},
    {0x02074170, PartyAction::READ_MAIL},
    {0x020741A4, PartyAction::TAKE_MAIL},
    {0x020743AC, PartyAction::BALL_SEAL},
    {0x02074E74, PartyAction::CHOOSE},
    {0x02075244, PartyAction::CUT},
    {0x020752D4, PartyAction::FLY},
    {0x0207528C, PartyAction::SURF},
    {0x02075274, PartyAction::STRENGTH},
    {0x020752A4, PartyAction::DEFOG},
    {0x0207525C, PartyAction::ROCK_SMASH},
    {0x020752EC, PartyAction::WATERFALL},
    {0x020752BC, PartyAction::ROCK_CLIMB},
    {0x02075304, PartyAction::FLASH},
    {0x0207531C, PartyAction::TELEPORT},
    {0x02075334, PartyAction::DIG},
    {0x0207534C, PartyAction::SWEET_SCENT},
    {0x02075364, PartyAction::CHATTER},
    {0x0207537C, PartyAction::MILK_DRINK},
    {0x02075398, PartyAction::SOFTBOILED},
};

//  Platinum put five steps in between, so the numbers behind them are lower here.
constexpr PartyStepEntry PARTY_STEPS[] = {
    {1, PartyPhase::CHOOSE_POKEMON},
    {4, PartyPhase::CHOOSE_POKEMON},
    {8, PartyPhase::CHOOSE_POKEMON},
    {17, PartyPhase::CHOOSE_POKEMON},
    {2, PartyPhase::CONTEXT_MENU},
    {13, PartyPhase::CONTEXT_MENU},
    {6, PartyPhase::MOVE_LIST},
    {3, PartyPhase::MESSAGE},
    {7, PartyPhase::MESSAGE},
    {11, PartyPhase::MESSAGE},
    {15, PartyPhase::MESSAGE},
    {16, PartyPhase::MESSAGE},
    {18, PartyPhase::MESSAGE},
    {19, PartyPhase::MESSAGE},
    {21, PartyPhase::MESSAGE},
    {10, PartyPhase::YES_NO},
    {23, PartyPhase::YES_NO},
    {24, PartyPhase::SWITCH_TARGET},
    {26, PartyPhase::HP_TRANSFER},
};

//  The game's table at 0x020F2224. Only the last one differs from Platinum's.
constexpr HealSpot HEAL_SPOTS[] = {
    {414, 8, 8},    //  the player's house
    {420, 8, 6},    //  Sandgem
    {428, 8, 6},    //  Floaroma
    {435, 8, 6},    //  Solaceon
    {443, 8, 6},    //  Celestic
    {6, 8, 6},      //  Jubilife
    {36, 8, 6},     //  Canalave
    {48, 8, 6},     //  Oreburgh
    {69, 8, 6},     //  Eterna
    {101, 8, 6},    //  Hearthome
    {123, 8, 6},    //  Pastoria
    {134, 8, 6},    //  Veilstone
    {151, 8, 6},    //  Sunyshore
    {168, 8, 6},    //  Snowpoint
    {173, 8, 6},    //  the League, south
    {189, 8, 6},    //  Fight Area
    {452, 8, 6},    //  Survival Area
    {459, 8, 6},    //  Resort Area
    {393, 8, 6},    //  Pal Park
    {175, 4, 6},    //  the League, north
};


//  What the two versions share.
Gen4Layout both_versions(uint32_t overlay_6){
    Gen4Layout at;
    at.first_revision = 5;
    at.last_revision = 5;
    at.applications = APPLICATIONS;
    at.script_waits = SCRIPT_WAITS;
    at.bag_actions = BAG_ACTIONS;
    at.party_actions = PARTY_ACTIONS;
    at.party_steps = PARTY_STEPS;
    at.heal_spots = HEAL_SPOTS;

    at.statics.application      = 0x02106FA8;
    at.statics.text_flags       = 0x02106FC4;
    at.statics.fade             = 0x021C46B4;
    at.statics.system           = 0x021C48B8;
    at.statics.text_paused      = 0x021C570C;
    at.statics.text_printers    = 0x021C5714;
    at.statics.save             = 0x021C59C8;
    at.statics.field_system     = 0x021C5A08;
    at.statics.temporary_flags  = 0x021C5A14;

    at.functions.new_game_field     = 0x02037304;
    at.functions.continue_field     = 0x020372D4;
    at.functions.field_map          = 0x021D7504;
    at.functions.naming_screen      = 0x020772E8;
    at.functions.summary_screen     = 0x02079C7C;
    at.functions.run_script         = 0x02038D48;
    at.functions.start_menu         = 0x020352E4;
    at.functions.shop               = 0x0223D4AC + overlay_6;
    at.functions.evolution          = 0x0206C8EC;
    at.functions.script_menu        = 0x021E1E58;
    at.functions.script_list        = 0x021E229C;
    at.functions.tutor_list         = NOT_THERE;    //  nobody teaches for shards
    at.functions.tutor_wait         = NOT_THERE;
    at.functions.party_message      = 0x02075CE4;
    at.functions.party_level_up     = 0x020765EC;
    at.functions.party_forget[0]    = 0x02076950;
    at.functions.party_forget[1]    = 0x02076DD4;
    at.functions.party_give_up[0]   = 0x020769FC;
    at.functions.party_give_up[1]   = 0x02076E80;
    at.functions.battle_command     = 0x02250A70;
    at.functions.battle_moves       = 0x0225103C;
    at.functions.battle_target      = 0x022512B4;
    at.functions.battle_bag_choice  = 0x02251484;
    at.functions.battle_party_choice= 0x022520A8;
    at.functions.battle_yes_no      = 0x02252544;
    at.functions.battle_experience  = 0x0223A79C;
    at.functions.battle_catch       = 0x0223B49C;
    at.functions.battle_bag         = 0x0221878C;
    at.functions.battle_party       = 0x02211EEC;

    at.system.bytes             = 0x70;

    at.script_menu.menu         = 0xB0;
    at.script_menu.choices      = 0xB4;
    at.script_menu.list         = 0x1B4;
    at.script_menu.list_choices = 0x1BC;
    at.script_menu.bytes        = 0x2D8;

    at.text_printer.active      = 0x23;
    at.text_printer.state       = 0x24;
    at.text_printer.bytes       = 0x30;

    at.save.body                = 0x214;
    at.save.count               = 0x20214;
    at.save.pages               = 0x20224;
    at.save.page_count          = 36;
    at.save.bytes               = 0x204A8;
    at.save.poketch.bytes       = 0xE8;
    at.save.misc.bytes          = 0x74C;
    at.save.boxes.id            = 35;

    //  The Gym of Hearthome City has questions instead of dark rooms.
    at.map_puzzle.dark_rooms    = NOT_THERE;

    at.field.land               = 0x24;
    at.field.matrix             = 0x28;
    at.field.objects            = 0x34;
    at.field.avatar             = 0x38;
    at.field.terrain            = 0x54;
    at.field.running            = 0x64;
    at.field.map_type           = 0x6C;
    at.field.bytes              = 0xB8;

    at.avatar.motion            = 0x10;
    at.avatar.avatar            = 0x18;
    at.avatar.gender            = 0x1C;
    at.avatar.object            = 0x2C;
    at.avatar.bytes             = 0x3C;

    at.land.offset_x            = NOT_THERE;
    at.land.offset_z            = NOT_THERE;
    at.land.offset_height       = NOT_THERE;
    at.land.bytes               = 0x104;
    at.triangles.used           = true;

    at.party_menu.menu          = 0x6FC;
    at.party_menu.callback      = 0xB14;
    at.party_menu.if_yes        = 0xB18;
    at.party_menu.target        = 0xB23;
    at.party_menu.cursor        = 0xB25;
    at.party_menu.bytes         = 0xB38;
    at.party_menu.step_question = 23;

    at.summary.page             = 0x68C;
    at.summary.cursor           = 0x68D;
    at.summary.bytes            = 0x69C;

    at.options.rows[1]          = 3;            //  sound comes after the two of battles
    at.options.rows[2]          = 1;
    at.options.rows[3]          = 2;
    at.options.yes_no           = NOT_THERE;
    at.options.bytes            = 0x2B4;
    at.options.asks_to_save     = false;

    at.main_menu.options        = 0xCC;
    at.main_menu.option_count   = 7;
    at.main_menu.alert          = 0x114;
    at.main_menu.bytes          = 0x15C;

    at.rowan.bytes              = 0xB4;

    at.shop.items               = 0x228;
    at.shop.item_count          = 0x22C;
    at.shop.state               = 0x22F;
    at.shop.kind                = 0x241;
    at.shop.item                = 0x242;
    at.shop.amount              = 0x244;
    at.shop.amount_max          = 0x246;
    at.shop.price               = 0x248;
    at.shop.bytes               = 0x24C;

    at.evolution.bytes          = 0x80;

    at.battle_setup.bytes       = 0x19C;

    at.battle.status            = 0x2408;
    at.battle.safari_balls      = 0x2410;
    at.battle.result            = 0x241C;
    at.battle.bytes             = 0x2444;

    at.battle_context.bytes     = 0x314C;

    at.subscreen.menu           = 0x69F;
    at.subscreen.sliding        = 0x6A2;
    at.subscreen.has_cancel     = 0x6A3;
    at.subscreen.cursor_visible = 0x6F0;
    at.subscreen.bytes          = 0x700;
    return at;
}

}

Gen4Layout diamond_us(){
    Gen4Layout at = both_versions(0);
    at.name = "Pokemon Diamond (US)";
    at.game_code = "ADAE";
    at.field_tasks = DIAMOND_FIELD_TASKS;
    return at;
}
Gen4Layout pearl_us(){
    Gen4Layout at = both_versions(PEARL_OVERLAY_6);
    at.name = "Pokemon Pearl (US)";
    at.game_code = "APAE";
    at.field_tasks = PEARL_FIELD_TASKS;
    return at;
}


}
}
}

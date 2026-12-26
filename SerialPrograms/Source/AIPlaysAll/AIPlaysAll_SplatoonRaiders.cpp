/*  AIPlaysAll Splatoon Raiders: Den farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_SplatoonRaiders.h"
#include "AIPlaysAll_SplatoonRaidersScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



namespace{

RaidersStep press(Button buttons, uint16_t rest_ms = 100){
    return RaidersStep{buttons, 0, 0, 100, rest_ms};
}
RaidersStep press_ahead(Button buttons, uint16_t rest_ms = 100){
    return RaidersStep{buttons, 0, 1, 100, rest_ms};
}
RaidersStep walk(double x, double y, uint16_t hold_ms, uint16_t rest_ms = 100){
    return RaidersStep{BUTTON_NONE, x, y, hold_ms, rest_ms};
}
RaidersStep shoot(double x, double y, uint16_t hold_ms, uint16_t rest_ms = 100){
    return RaidersStep{BUTTON_ZR, x, y, hold_ms, rest_ms};
}

//  Where the light of the chest is when it is straight ahead of the player.
constexpr double CHEST_AHEAD = 0.51;

}

RaidersRoute raiders_route(RaidersDen den){
    RaidersRoute route;
    switch (den){
    case RaidersDen::TEMPRAH:
        //  From wall to wall in front of the place where everything comes up.
        //  X calls the bot, which would stand in the way otherwise.
        route.start_ms = 800;
        route.opening = {
            press(BUTTON_L, 50),
            press(BUTTON_R, 50),
            press(BUTTON_X),
            shoot(1, 0, 2000, 1000),
        };
        route.sweeps = {{
            press(BUTTON_X),
            shoot(-1, 0, 4000),
            press(BUTTON_X),
            shoot(1, 0, 4000),
        }};
        route.to_chest = {
            press(BUTTON_X),
            shoot(-1, 0, 1750),
        };
        return route;

    case RaidersDen::PLEYN:
        //  To the right and back, then to the left and back, with a rest for
        //  the ink and new gadgets each time.
        route.start_ms = 2000;
        route.opening = {
            walk(0, 1, 1000),
        };
        for (double side : {1.0, -1.0}){
            route.sweeps.push_back({
                press(BUTTON_L, 50),
                press(BUTTON_R, 50),
                press(BUTTON_X),
                shoot(side, 0, 4000, 2500),
                press(BUTTON_X),
                shoot(-side, 0, 4000, 50),
                press(BUTTON_L, 50),
                press(BUTTON_R, 2500),
            });
        }
        //  It comes up straight ahead, hidden behind the player.
        route.chest_in_view = false;
        route.to_chest = {
            walk(0, 1, 3500),
        };
        return route;

    case RaidersDen::AWLMUN:
        //  Over the water in one go with the gadgets, straight at the big
        //  ones that throw the most Power Eggs.
        route.start_ms = 2500;
        route.opening = {
            press(BUTTON_B),
            press_ahead(BUTTON_B),
            press_ahead(BUTTON_L),
            walk(0, 1, 1000),
            press_ahead(BUTTON_R),
            walk(0, 1, 1000),
            press_ahead(BUTTON_B),
            press_ahead(BUTTON_L),
            walk(0, 1, 1000),
            press_ahead(BUTTON_R),
            walk(0, 1, 1000),
            press_ahead(BUTTON_L),
            walk(0, 1, 1000),
            press_ahead(BUTTON_R),
            walk(0, 1, 3000),
        };
        route.sweeps = {
            {
                shoot(1, 0, 3000),
                shoot(-1, 0, 5000),
                shoot(1, 0, 2500),
                shoot(0, 1, 3500),
                shoot(1, 0, 3500),
                shoot(-1, 0, 3500),
            },
            {
                shoot(1, 0, 3500),
                shoot(-1, 0, 3500),
            },
        };
        route.repeat_from = 1;
        //  It comes up behind the player.
        route.chest_in_view = false;
        route.to_chest = {
            shoot(0, -1, 3500),
        };
        return route;

    case RaidersDen::AWLMUN_CRATES:
        //  Only the crates with weapons, and out again.
        route.start_ms = 4500;
        route.opening = {
            RaidersStep{BUTTON_NONE, 0, 0, 450, 100, 1},
            press(BUTTON_B, 250),
            press(BUTTON_B),
            press_ahead(BUTTON_L, 250),
            press_ahead(BUTTON_L),
            press_ahead(BUTTON_R, 1000),
            press_ahead(BUTTON_R),
            walk(0, 1, 2500, 200),
            press(BUTTON_A),
            press(BUTTON_A, 6000),
        };
        route.leave = true;
        return route;

    case RaidersDen::OWN_ROUTE:
        route.start_ms = 1000;
        return route;
    }
    return route;
}

uint64_t raiders_steps_ms(const std::vector<RaidersStep>& steps){
    uint64_t total = 0;
    for (const RaidersStep& step : steps){
        total += (uint64_t)step.hold_ms + step.rest_ms;
    }
    return total;
}

int64_t raiders_steps_sideways(const std::vector<RaidersStep>& steps){
    double total = 0;
    for (const RaidersStep& step : steps){
        total += step.x * step.hold_ms;
    }
    return std::llround(total);
}

size_t raiders_sweep_index(const RaidersRoute& route, size_t count){
    const size_t sweeps = route.sweeps.size();
    if (count < sweeps){
        return count;
    }
    return route.repeat_from + (count - route.repeat_from) % (sweeps - route.repeat_from);
}

int chest_sideways_ms(double light_x, int ms_per_width){
    const double off = light_x - CHEST_AHEAD;
    if (std::abs(off) <= 0.025){
        return 0;
    }
    const int ms = std::clamp((int)(std::abs(off) * ms_per_width), 150, 1500);
    return off < 0 ? -ms : ms;
}

double chest_steering(double light_x){
    return std::clamp((light_x - CHEST_AHEAD) * 3, -0.5, 0.5);
}



namespace{

//  A picture of the size of a capture card with parts of it in a colour.
struct Painted{
    ImageRGB32 image;

    Painted(uint32_t colour, size_t width = 1280, size_t height = 720)
        : image(width, height)
    {
        image.fill(colour);
    }
    Painted& paint(double x, double y, double width, double height, uint32_t colour){
        const size_t left = (size_t)(x * (double)image.width());
        const size_t top = (size_t)(y * (double)image.height());
        const size_t right = std::min((size_t)((x + width) * (double)image.width()) + 1, image.width());
        const size_t bottom = std::min((size_t)((y + height) * (double)image.height()) + 1, image.height());
        for (size_t py = top; py < bottom; py++){
            for (size_t px = left; px < right; px++){
                image.pixel(px, py) = colour;
            }
        }
        return *this;
    }
};

//  The bar of the Power Eggs over a den, "eggs" full (0 to 1).
Painted painted_raid(double eggs, uint32_t den = 0xff6a7a72, size_t width = 1280, size_t height = 720){
    Painted picture(den, width, height);
    picture.paint(0.350, 0.050, 0.018, 0.026, 0xfff05a1e);
    picture.paint(0.380, 0.050, 0.302, 0.026, 0xff101010);
    if (eggs > 0){
        picture.paint(0.380, 0.050, 0.302 * eggs, 0.026, 0xffff9a10);
    }
    return picture;
}

class Test_SplatoonRaiders_Screens : public UnitTest{
public:
    Test_SplatoonRaiders_Screens()
        : UnitTest("AIPlaysAll::SplatoonRaiders - which screen a picture shows, the Power Eggs and the light of the chest")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto shows = [&](const Painted& picture, RaidersScreen screen, const std::string& what){
            const RaidersPicture read = read_raiders_screen(picture.image);
            check(read.screen == screen, what + " is read as " + raiders_screen_name(read.screen));
        };

        //  The colours as measured on the recordings.
        shows(Painted(0xff000000), RaidersScreen::BLACK, "black");
        shows(Painted(0xff2d2d2d), RaidersScreen::PAIRING, "the grey of the Switch");
        shows(Painted(0xff9b9969), RaidersScreen::LOOT, "the khaki of the loot");
        shows(Painted(0xff6a7a72), RaidersScreen::UNKNOWN, "a den without anything else");
        check(read_raiders_screen(ImageViewRGB32()).screen == RaidersScreen::UNKNOWN, "no picture is no screen");

        Painted map(0xff17a291);
        map.paint(0.07, 0.25, 0.35, 0.40, 0xffd0602c);
        map.paint(0.08, 0.66, 0.33, 0.08, 0xff69463e);
        shows(map, RaidersScreen::MAP, "the map");
        map.paint(0.00, 0.76, 0.12, 0.24, 0xff8a7a50);
        shows(map, RaidersScreen::MAP, "the map with land in its corner");
        map.paint(0.58, 0.19, 0.38, 0.62, 0xff30120c);
        map.paint(0.61, 0.31, 0.32, 0.12, 0xffc44c4b);
        shows(map, RaidersScreen::RAID_CARD, "the card of the raid");

        Painted menu(0xff6b98b0);
        menu.paint(0.37, 0.10, 0.26, 0.07, 0xff247c57);
        menu.paint(0.33, 0.22, 0.58, 0.70, 0xff0b6656);
        shows(menu, RaidersScreen::SHIP_MENU, "the menu of the ship");
        check(!read_raiders_screen(menu.image).treasure_map_selected, "the Treasure Map is not selected");
        menu.paint(0.09, 0.25, 0.22, 0.10, 0xffe47c53);
        check(read_raiders_screen(menu.image).treasure_map_selected, "the Treasure Map is selected");

        Painted got(0xff9a9070);
        got.paint(0.02, 0.10, 0.55, 0.86, 0xff00614f);
        shows(got, RaidersScreen::WHAT_YOU_GOT, "what you got");

        Painted results(0xff9a9070);
        results.paint(0.50, 0.15, 0.43, 0.17, 0xff1c1c20);
        results.paint(0.495, 0.34, 0.44, 0.52, 0xff02746e);
        shows(results, RaidersScreen::RESULTS, "the results");

        Painted treasure(0xffda4e1f);
        treasure.paint(0.30, 0.40, 0.40, 0.55, 0xff8a6a3c);
        shows(treasure, RaidersScreen::TREASURE, "the chest that was taken");

        Painted failed(0xff586c60);
        failed.paint(0.00, 0.43, 1.00, 0.16, 0xff12291f);
        shows(failed, RaidersScreen::FAILED, "a raid that failed");

        Painted descent(0xff000000);
        descent.paint(0.00, 0.00, 1.00, 0.21, 0xffdae5e0);
        descent.paint(0.25, 0.48, 0.50, 0.45, 0xff0c5058);
        shows(descent, RaidersScreen::DESCENT, "the way down");

        Painted player(0xff6a7a72);
        player.paint(0.05, 0.915, 0.15, 0.04, 0xff3cdc96);
        shows(player, RaidersScreen::PLAYER, "the player on the ship");
        shows(Painted(0xff659aaa), RaidersScreen::UNKNOWN, "a cloudy sky");
        shows(Painted(0xff4eadf2), RaidersScreen::UNKNOWN, "blue ink");

        //  The Power Eggs, also in a smaller picture.
        for (double eggs : {0.0, 0.3, 0.55, 1.0}){
            for (size_t height : {(size_t)360, (size_t)720, (size_t)1080}){
                const RaidersPicture read = read_raiders_screen(
                    painted_raid(eggs, 0xff6a7a72, height * 16 / 9, height).image
                );
                check(
                    read.screen == RaidersScreen::RAID && std::abs(read.eggs - eggs) < 0.03,
                    "Power Eggs at " + std::to_string(eggs) + " read as " + std::to_string(read.eggs) + " in " +
                        std::to_string(height) + " lines, on " + raiders_screen_name(read.screen)
                );
            }
        }

        //  Full: the bar runs empty after it was nearly full.
        PowerEggs eggs;
        for (double seen : {0.0, 0.0, 0.2, 0.5, 0.9, 1.0, 0.6, 0.0}){
            check(!eggs.see(seen), "not full yet");
        }
        check(eggs.see(0.0), "full: the bar ran empty");
        PowerEggs new_raid;
        check(!new_raid.see(0.4) && !new_raid.see(0) && !new_raid.see(0), "a half full bar that is not seen is not full");

        //  The light of the chest, also in a darker picture.
        check(!find_chest_light(painted_raid(0).image), "no chest");
        for (uint32_t percent : {100, 75}){
            auto dimmed = [percent](uint32_t colour){
                auto part = [&](int shift){ return (((colour >> shift) & 0xff) * percent / 100) << shift; };
                return 0xff000000 | part(16) | part(8) | part(0);
            };
            const std::string brightness = " at " + std::to_string(percent) + "% brightness";
            Painted chest = painted_raid(0, dimmed(0xff7a55e0));
            //  The numbers of the game, and the yellow gadget at the left.
            chest.paint(0.30, 0.05, 0.03, 0.04, dimmed(0xfffdfdfd));
            chest.paint(0.38, 0.59, 0.04, 0.06, dimmed(0xffe0d050));
            check(!find_chest_light(chest.image), "a gadget is no chest" + brightness);
            chest.paint(0.38, 0.44, 0.06, 0.07, dimmed(0xfff3eb60));
            chest.paint(0.00, 0.10, 0.08, 0.80, dimmed(0xfff3eb60));
            const std::optional<ChestLight> light = find_chest_light(chest.image);
            check(
                light && std::abs(light->x - 0.41) < 0.01,
                "the light of the chest, not the one at the side" + brightness
            );
            check(!find_chest_glow(chest.image), "no glow yet" + brightness);
            chest.paint(0.38, 0.44, 0.06, 0.07, dimmed(0xff8a6a3c));
            chest.paint(0.55, 0.60, 0.10, 0.04, dimmed(0xfffafaf0));
            const std::optional<ChestLight> glow = find_chest_glow(chest.image);
            check(glow && std::abs(glow->x - 0.60) < 0.01, "the glow of the chest close by" + brightness);
            check(!find_chest_light(chest.image), "close by its light is out" + brightness);
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_SplatoonRaiders_Routes : public UnitTest{
public:
    Test_SplatoonRaiders_Routes()
        : UnitTest("AIPlaysAll::SplatoonRaiders - the routes through the dens and the walk to the chest")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        for (RaidersDen den : {RaidersDen::TEMPRAH, RaidersDen::PLEYN, RaidersDen::AWLMUN}){
            const RaidersRoute route = raiders_route(den);
            const std::string name = "route " + std::to_string((int)den);
            check(!route.leave && !route.sweeps.empty() && route.repeat_from < route.sweeps.size(), name + " has sweeps");
            for (size_t count = 0; count < 10; count++){
                const size_t index = raiders_sweep_index(route, count);
                check(index < route.sweeps.size(), name + ": sweep " + std::to_string(count));
                if (count < route.repeat_from){
                    continue;
                }
                //  A sweep that comes again ends where it started, and is
                //  short: after the Power Eggs are full the health runs out.
                check(raiders_steps_sideways(route.sweeps[index]) == 0, name + ": a sweep ends where it started");
                check(raiders_steps_ms(route.sweeps[index]) < 15000, name + ": a sweep takes less than 15 seconds");
            }
        }
        const RaidersRoute pleyn = raiders_route(RaidersDen::PLEYN);
        check(
            raiders_sweep_index(pleyn, 2) == 0 && raiders_sweep_index(pleyn, 3) == 1,
            "Pleyn: right, left, right, left"
        );
        const RaidersRoute awlmun = raiders_route(RaidersDen::AWLMUN);
        check(
            raiders_sweep_index(awlmun, 0) == 0 && raiders_sweep_index(awlmun, 1) == 1 && raiders_sweep_index(awlmun, 7) == 1,
            "Awlmun: the first sweep once, then the second one"
        );
        const RaidersRoute crates = raiders_route(RaidersDen::AWLMUN_CRATES);
        check(crates.leave && crates.sweeps.empty() && !crates.opening.empty(), "the crates: a route without a chest");

        //  To the chest: left when its light is at the left, never long.
        check(chest_sideways_ms(0.51, 12000) == 0 && chest_sideways_ms(0.49, 12000) == 0, "the chest is straight ahead");
        check(chest_sideways_ms(0.42, 12000) == -1080 || chest_sideways_ms(0.42, 12000) == -1079, "the chest at the left: " +
            std::to_string(chest_sideways_ms(0.42, 12000)));
        check(chest_sideways_ms(0.56, 12000) > 500 && chest_sideways_ms(0.56, 12000) < 700, "the chest at the right");
        check(chest_sideways_ms(0.95, 12000) == 1500 && chest_sideways_ms(0.54, 1000) == 150, "not too long, not too short");
        check(chest_steering(0.51) == 0 && chest_steering(0.56) > 0.1 && chest_steering(0.1) == -0.5, "the stick on the way");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SplatoonRaiders(UnitTestDatabase& database){
    database.add<Test_SplatoonRaiders_Screens>();
    database.add<Test_SplatoonRaiders_Routes>();
}



void add_splatoon_raiders_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Splatoon Raiders ----");
    list.emplace_back(std::make_unique<RaidersDenFarmer_Descriptor>());
}


RaidersDenFarmer_Descriptor::RaidersDenFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "SplatoonRaiders:DenFarmer",
        "Splatoon Raiders", "Den farmer",
        "",
        "Raid the same den again and again, for experience, gadget parts, materials and weapons.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct RaidersDenFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
        , chests(m_stats["Chests"])
        , missed(m_stats["Chests missed"])
        , failed(m_stats["Raids failed"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Chests");
        m_display_order.emplace_back("Chests missed", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Raids failed", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& chests;
    std::atomic<uint64_t>& missed;
    std::atomic<uint64_t>& failed;
};
std::unique_ptr<StatsTracker> RaidersDenFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> RaidersDenFarmer_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession& system
) const{
    return std::make_unique<RaidersDenFarmer>(system);
}


RaidersDenFarmer::RaidersDenFarmer(GameConsole::ConsoleSystemSession& session)
    : m_session(session)
    , HOW_TO(
        "<b>Before you start:</b> clear the den once by hand on the difficulty you want, and turn Gyro off in the "
        "Options of the game. The bond with your Bot Buddy should be at its highest, or scenes with it come in "
        "between. Then open the Treasure Map, pick the den and stop at \"Go on a raid here?\", with the difficulty "
        "selected. Start this program there: the game remembers the den and the difficulty after every raid.<br><br>"
        "Every round it starts the raid, plays the route until the Power Eggs are full, swims to the light of the "
        "treasure chest and goes through the results back to the map. It reads the screens by their colours, in any "
        "language of the game.<br><br>"
        "Experimental: not tried on a Switch yet. Stay with it for the first rounds."
    )
    , GEAR(
        "<b>Gear:</b> a route needs gear that clears the den on that difficulty. The routes were worked out on "
        "Super Spicy, with a player and a weapon of level 50 or more.<br>"
        "<b>Temprah Den and Pleyn Den:</b> Ultra Tactical Tank, Torqscrew on L and Shot Pot on R, both with Auto "
        "Trigger on Hit (in Temprah Den the route throws them only once). On the Torqscrew also Suction Force Up "
        "and, for Temprah Den, Mega Power Egg Collection. A strong shooter or blaster, for Temprah Den with the "
        "weapon power Explosive Ferment. The most experience.<br>"
        "<b>Awlmun Den:</b> Ultra Speed Tank, Jump Bomb on L with Double Trouble, Slow Fall and Jump Power Up, Dash "
        "Bomb on R with Double Trouble, Change Dash Distance and Jump Bump, and a relic for a second jump in the "
        "air: the route flies over the water with them. The shortest rounds.<br>"
        "<b>Awlmun Den, only the crates:</b> the same, with Shot Pot on A, also with Double Trouble (the route "
        "throws two), Range Up and Multi Shot. Breaks the weapon crates and leaves the raid. A full Weapon Stash is "
        "yours to empty.<br>"
        "<b>My own route:</b> any den. Record with Macro how you clear it, from the moment you can walk until the "
        "Power Eggs are full; the program does the rest."
    )
    , DEN(
        "<b>Route:</b>",
        {
            {RaidersDen::TEMPRAH, "temprah", "Temprah Den"},
            {RaidersDen::PLEYN, "pleyn", "Pleyn Den"},
            {RaidersDen::AWLMUN, "awlmun", "Awlmun Den"},
            {RaidersDen::AWLMUN_CRATES, "awlmun-crates", "Awlmun Den, only the crates"},
            {RaidersDen::OWN_ROUTE, "own", "My own route (a macro)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        RaidersDen::TEMPRAH
    )
    , OWN_MACRO(
        false,
        "<b>Macro of my own route:</b><br>Its name, as saved in Macro. Only for \"My own route\".",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "my den"
    )
    , ROUNDS(
        "<b>Rounds:</b><br>Stop after this many raids. 0 goes on until you stop it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 100000
    )
    , MINUTES(
        "<b>Minutes:</b><br>Start no new raid after this many minutes. 0 is no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 10080
    )
    , EXTRA_START_MS(
        "<b>Extra wait before the route (ms):</b><br>After the player has landed in the den. Raise it if the first "
        "steps of the route are lost.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 10000
    )
    , ONLY_READ(
        "<b>Only read:</b><br>Write in the log which screen the program sees, without pressing anything, while you "
        "play a round by hand. For a first look at whether your capture card's colours are right.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(GEAR);
    PA_ADD_OPTION(DEN);
    PA_ADD_OPTION(OWN_MACRO);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(EXTRA_START_MS);
    PA_ADD_OPTION(ONLY_READ);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



namespace{

constexpr Milliseconds LOOK_EVERY(250);

//  Watches the raid while the route is played: when the Power Eggs are full,
//  and when the raid is over.
class RaidWatcher : public VisualInferenceCallback{
public:
    RaidWatcher()
        : VisualInferenceCallback("RaidersRaid")
    {}

    bool eggs_full() const{ return m_eggs_full.load(std::memory_order_acquire); }
    //  When that was seen; only once it is so.
    WallClock eggs_full_at() const{ return m_eggs_full_at; }
    bool chest_taken() const{ return m_chest_taken.load(std::memory_order_acquire); }
    bool failed() const{ return m_failed.load(std::memory_order_acquire); }

    virtual void make_overlays(VideoOverlaySet&) const override{}

    //  True: the raid is over.
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        const RaidersPicture picture = read_raiders_screen(frame);
        if (picture.screen != m_last){
            m_last = picture.screen;
            m_since = timestamp;
            m_times = 0;
        }
        m_times++;
        const Milliseconds shown = std::chrono::duration_cast<Milliseconds>(timestamp - m_since);

        switch (picture.screen){
        case RaidersScreen::RAID:
            if (!eggs_full() && m_eggs.see(picture.eggs)){
                m_eggs_full_at = current_time();
                m_eggs_full.store(true, std::memory_order_release);
            }
            return false;
        case RaidersScreen::TREASURE:
            m_chest_taken.store(m_times >= 2, std::memory_order_release);
            return m_times >= 2;
        case RaidersScreen::FAILED:
            m_failed.store(m_times >= 2, std::memory_order_release);
            return m_times >= 2;
        case RaidersScreen::BLACK:
            //  A player that is splatted sees it for a moment too.
            return shown >= Milliseconds(1500);
        case RaidersScreen::RESULTS:
        case RaidersScreen::LOOT:
        case RaidersScreen::WHAT_YOU_GOT:
        case RaidersScreen::MAP:
        case RaidersScreen::RAID_CARD:
            return shown >= Milliseconds(1000);
        default:
            return false;
        }
    }

private:
    PowerEggs m_eggs;
    RaidersScreen m_last = RaidersScreen::UNKNOWN;
    WallClock m_since = current_time();
    int m_times = 0;
    WallClock m_eggs_full_at = WallClock::min();
    std::atomic<bool> m_eggs_full{false};
    std::atomic<bool> m_chest_taken{false};
    std::atomic<bool> m_failed{false};
};


enum class RoundEnd{
    CHEST,          //  The chest was taken.
    CRATES,         //  A route without a chest is over.
    CHEST_MISSED,   //  The Power Eggs were full, and the chest not reached.
    FAILED,         //  The raid ended before the Power Eggs were full.
};


//  What the rounds are made of. The context is the one of the program.
class DenRounds{
public:
    DenRounds(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        RaidersRoute route, std::string own_macro
    )
        : m_env(env)
        , m_context(context)
        , m_route(std::move(route))
        , m_own_macro(std::move(own_macro))
    {}

    //  From whatever is on the screen to "Go on a raid here?".
    void go_to_raid_card();
    //  From there into the den. False: this did not start a raid.
    bool enter_den();
    RoundEnd play_den(Milliseconds extra_start);

private:
    RaidersPicture look() const;
    std::optional<ChestLight> look_for_chest() const;
    //  Also when it is close by: its light, or the chest that takes its place.
    //  "expected": where in the picture it was; nothing if that is not known.
    std::optional<ChestLight> look_near_chest(std::optional<double> expected) const;
    void tap(Button button, Milliseconds after);
    void play(ProControllerContext& context, const std::vector<RaidersStep>& steps) const;
    void play_route(ProControllerContext& context, const RaidWatcher& watcher) const;
    void line_up_with_chest(ProControllerContext& context) const;
    void swim_to_chest(ProControllerContext& context, std::optional<double> light_x) const;
    void go_to_chest(ProControllerContext& context, WallClock eggs_full_at) const;
    void leave_raid();

    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    const RaidersRoute m_route;
    const std::string m_own_macro;
};

RaidersPicture DenRounds::look() const{
    const VideoSnapshot snapshot = m_env.console.video().snapshot();
    return snapshot ? read_raiders_screen(*snapshot.frame) : RaidersPicture();
}

std::optional<ChestLight> DenRounds::look_for_chest() const{
    const VideoSnapshot snapshot = m_env.console.video().snapshot();
    if (!snapshot){
        return std::nullopt;
    }
    return find_chest_light(*snapshot.frame);
}

std::optional<ChestLight> DenRounds::look_near_chest(std::optional<double> expected) const{
    const VideoSnapshot snapshot = m_env.console.video().snapshot();
    if (!snapshot){
        return std::nullopt;
    }
    if (const std::optional<ChestLight> light = find_chest_light(*snapshot.frame)){
        return light;
    }
    const std::optional<ChestLight> glow = find_chest_glow(*snapshot.frame);
    if (glow && expected && std::abs(glow->x - *expected) > 0.15){
        //  Something else that is white.
        return std::nullopt;
    }
    return glow;
}

void DenRounds::tap(Button button, Milliseconds after){
    pbf_press_button(m_context, button, Milliseconds(100), after);
    m_context.wait_for_all_requests();
}

void DenRounds::play(ProControllerContext& context, const std::vector<RaidersStep>& steps) const{
    for (const RaidersStep& step : steps){
        pbf_controller_state(
            context, step.buttons, DPAD_NONE, {step.x, step.y}, {step.look_x, 0}, Milliseconds(step.hold_ms)
        );
        pbf_wait(context, Milliseconds(step.rest_ms));
    }
    context.wait_for_all_requests();
}

void DenRounds::go_to_raid_card(){
    //  A round trip takes about half a minute.
    const WallClock deadline = current_time() + std::chrono::minutes(4);
    RaidersScreen last = RaidersScreen::UNKNOWN;
    int times = 0;
    int unknown_presses = 0;
    int pairing_presses = 0;
    //  How long it has been in a raid that should be over.
    int in_raid = 0;
    int menu_steps = 0;
    //  What was on the way, for the log: one line a round.
    std::string way;

    while (true){
        m_context.wait_for(LOOK_EVERY);
        const RaidersPicture picture = look();
        if (picture.screen != last){
            last = picture.screen;
            times = 0;
        }
        times++;
        if (current_time() >= deadline){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                std::string("\"Go on a raid here?\" was not reached in 4 minutes. The last thing on the screen: ") +
                    raiders_screen_name(last) + ".",
                m_env.console
            );
        }

        //  Two looks in a row: a screen that comes or goes can look like
        //  another one for a moment. After a press it starts over.
        if (times < 2){
            continue;
        }
        if (times == 2 && picture.screen != RaidersScreen::BLACK && !way.ends_with(raiders_screen_name(last))){
            way += (way.empty() ? "" : ", ") + std::string(raiders_screen_name(last));
        }
        auto pressed = [&](){ times = 0; };

        switch (picture.screen){
        case RaidersScreen::RAID_CARD:
            m_env.log("On the way: " + way + ".");
            return;

        case RaidersScreen::MAP:
            tap(BUTTON_A, Milliseconds(1000));
            pressed();
            break;

        case RaidersScreen::SHIP_MENU:
            if (picture.treasure_map_selected){
                tap(BUTTON_A, Milliseconds(800));
                pressed();
            }else if (times >= 4){
                //  Up to the first line; out of the menu if it is not there.
                if (++menu_steps % 7 == 0){
                    tap(BUTTON_X, Milliseconds(1000));
                }else{
                    pbf_press_dpad(m_context, DPAD_UP, Milliseconds(100), Milliseconds(300));
                    m_context.wait_for_all_requests();
                }
                pressed();
            }
            break;

        case RaidersScreen::RESULTS:
        case RaidersScreen::LOOT:
        case RaidersScreen::WHAT_YOU_GOT:
            tap(BUTTON_A, Milliseconds(700));
            pressed();
            break;

        case RaidersScreen::PLAYER:
            //  On the ship: its menu. In a raid, X only calls the bot.
            if (times >= 3){
                tap(BUTTON_X, Milliseconds(800));
                pressed();
            }
            break;

        case RaidersScreen::PAIRING:
            tap(pairing_presses++ % 2 == 0 ? BUTTON_L | BUTTON_R : BUTTON_A, Milliseconds(1500));
            pressed();
            break;

        case RaidersScreen::RAID:
            if (++in_raid >= 60){
                m_env.log("Still in the raid: leaving it.", COLOR_ORANGE);
                leave_raid();
                in_raid = 0;
                pressed();
            }
            break;

        case RaidersScreen::UNKNOWN:
            //  Scenes, a new record, a full Weapon Stash, ...: mostly A, then
            //  B, then the menu.
            if (times >= 16){
                static const Button BUTTONS[] = {BUTTON_A, BUTTON_A, BUTTON_B, BUTTON_B, BUTTON_X};
                tap(BUTTONS[unknown_presses++ % 5], Milliseconds(500));
                pressed();
            }
            break;

        case RaidersScreen::BLACK:
        case RaidersScreen::DESCENT:
        case RaidersScreen::TREASURE:
        case RaidersScreen::FAILED:
            break;
        }
    }
}

bool DenRounds::enter_den(){
    tap(BUTTON_A, Milliseconds(1500));

    const WallClock deadline = current_time() + std::chrono::seconds(90);
    RaidersScreen last = RaidersScreen::UNKNOWN;
    int times = 0;
    bool on_the_way = false;
    while (current_time() < deadline){
        m_context.wait_for(LOOK_EVERY);
        const RaidersScreen screen = look().screen;
        times = screen == last ? times + 1 : 1;
        last = screen;

        switch (screen){
        case RaidersScreen::RAID:
        case RaidersScreen::PLAYER:
            if (times >= 2){
                return true;
            }
            break;
        case RaidersScreen::DESCENT:
            on_the_way = true;
            break;
        case RaidersScreen::RAID_CARD:
            //  The press was lost.
            if (times >= 6){
                tap(BUTTON_A, Milliseconds(1500));
                times = 0;
            }
            break;
        case RaidersScreen::UNKNOWN:
            //  The scene with the crane. Not once it goes down: A is a
            //  gadget in the den.
            if (times >= (on_the_way ? 40 : 4)){
                tap(BUTTON_A, Milliseconds(500));
                times = 0;
            }
            break;
        case RaidersScreen::MAP:
        case RaidersScreen::SHIP_MENU:
        case RaidersScreen::RESULTS:
        case RaidersScreen::LOOT:
        case RaidersScreen::WHAT_YOU_GOT:
        case RaidersScreen::PAIRING:
            if (times >= 8){
                return false;
            }
            break;
        case RaidersScreen::BLACK:
        case RaidersScreen::TREASURE:
        case RaidersScreen::FAILED:
            break;
        }
    }
    return false;
}

void DenRounds::line_up_with_chest(ProControllerContext& context) const{
    //  A walk of 1.75 seconds moved the light by 0.10 to 0.14 of the picture.
    int ms_per_width = 12000;
    int last_ms = 0;
    for (int tries = 0; tries < 5; tries++){
        const std::optional<ChestLight> light = look_for_chest();
        if (!light){
            return;
        }
        const int ms = chest_sideways_ms(light->x, ms_per_width);
        if (ms == 0){
            return;
        }
        if ((ms < 0) != (last_ms < 0) && last_ms != 0){
            //  Too far: smaller steps.
            ms_per_width /= 2;
        }
        last_ms = ms;
        pbf_move_left_joystick(
            context, {ms < 0 ? -1.0 : 1.0, 0}, Milliseconds(std::abs(ms)), Milliseconds(300)
        );
        context.wait_for_all_requests();
    }
}

void DenRounds::swim_to_chest(ProControllerContext& context, std::optional<double> light_x) const{
    //  Three to four seconds to the chest. The platform of Temprah Den ends
    //  seven seconds away: not into the water.
    const WallClock deadline = current_time() + Milliseconds(5000);
    bool close_by = false;
    int lost = 0;
    while (current_time() < deadline){
        std::optional<ChestLight> light = look_for_chest();
        if (!light && light_x){
            light = look_near_chest(light_x);
            close_by = close_by || light.has_value();
        }
        if (light){
            light_x = light->x;
            lost = 0;
        }else if (close_by && ++lost >= 2){
            //  Past it.
            return;
        }
        //  The squid jumps, so that a ledge or a gap in the ink is no wall.
        const double x = light ? chest_steering(light->x) : 0;
        pbf_controller_state(context, BUTTON_B | BUTTON_ZL, DPAD_NONE, {x, 1}, {0, 0}, Milliseconds(600));
        pbf_controller_state(context, BUTTON_ZL, DPAD_NONE, {x, 1}, {0, 0}, Milliseconds(100));
        context.wait_for_all_requests();
    }
}

void DenRounds::go_to_chest(ProControllerContext& context, WallClock eggs_full_at) const{
    //  The chest flies up and lands some three seconds after the Power Eggs
    //  are full, and its light stands still from the sixth second on. The
    //  health runs out in half a minute: no longer than needed.
    bool seen = false;
    if (m_route.chest_in_view){
        context.wait_until(eggs_full_at + std::chrono::seconds(6));
        const WallClock deadline = std::max(
            eggs_full_at + std::chrono::seconds(9), current_time() + Milliseconds(1500)
        );
        std::optional<ChestLight> before = look_for_chest();
        while (!seen && current_time() < deadline){
            //  Its rays turn, so not to the point.
            context.wait_for(Milliseconds(400));
            const std::optional<ChestLight> now = look_for_chest();
            seen = before && now && std::abs(before->x - now->x) <= 0.03;
            before = now;
        }
    }else{
        context.wait_until(eggs_full_at + std::chrono::seconds(4));
    }

    if (seen){
        //  The bot stands in front of the chest it dug up: X calls it away,
        //  and it drives past in front of the player.
        const WallClock called = current_time();
        play(context, {press(BUTTON_X)});
        line_up_with_chest(context);
        context.wait_until(called + Milliseconds(1700));
        swim_to_chest(context, CHEST_AHEAD);
    }else if (!m_route.to_chest.empty()){
        play(context, m_route.to_chest);
        if (m_route.chest_in_view){
            swim_to_chest(context, std::nullopt);
        }
    }

    //  Not there: look around for it, and try once more. When the chest was
    //  touched after all, its screen comes within three seconds and ends this.
    for (int turn = 0; turn < 8; turn++){
        pbf_move_right_joystick(context, {1, 0}, Milliseconds(400), Milliseconds(400));
        context.wait_for_all_requests();
        if (const std::optional<ChestLight> light = look_near_chest(std::nullopt)){
            line_up_with_chest(context);
            swim_to_chest(context, light->x);
            context.wait_for(Milliseconds(4000));
            return;
        }
    }
}

void DenRounds::play_route(ProControllerContext& context, const RaidWatcher& watcher) const{
    if (m_own_macro.empty()){
        play(context, m_route.opening);
    }else{
        play_macro_once(m_env, context, m_own_macro, 100);
    }
    if (m_route.leave){
        return;
    }

    //  The clock of a raid is at most a few minutes: it ends by itself.
    const WallClock deadline = current_time() + std::chrono::minutes(3);
    for (size_t sweep = 0; !watcher.eggs_full() && current_time() < deadline; sweep++){
        if (m_route.sweeps.empty()){
            //  An own route: the last eggs are still on their way.
            if (sweep >= 20){
                return;
            }
            context.wait_for(Milliseconds(500));
            continue;
        }
        if (sweep >= 2){
            //  The Showstopper. Nothing happens while it is not charged.
            play(context, {press(BUTTON_RCLICK)});
        }
        play(context, m_route.sweeps[raiders_sweep_index(m_route, sweep)]);
    }
    if (watcher.eggs_full()){
        go_to_chest(context, watcher.eggs_full_at());
    }
}

RoundEnd DenRounds::play_den(Milliseconds extra_start){
    pbf_wait(m_context, Milliseconds(m_route.start_ms) + extra_start);
    m_context.wait_for_all_requests();

    RaidWatcher watcher;
    const int ret = run_until<ProControllerContext>(
        m_env.console, m_context,
        [&](ProControllerContext& context){
            play_route(context, watcher);
        },
        {{watcher, Milliseconds(200)}}
    );
    if (watcher.chest_taken()){
        return RoundEnd::CHEST;
    }
    if (ret < 0){
        leave_raid();
        if (m_route.leave){
            return RoundEnd::CRATES;
        }
    }
    return watcher.eggs_full() ? RoundEnd::CHEST_MISSED : RoundEnd::FAILED;
}

void DenRounds::leave_raid(){
    //  + pauses the raid: "Return to Hideout Ship" is below "Continue", and
    //  the question after it starts at no.
    pbf_press_button(m_context, BUTTON_PLUS, Milliseconds(100), Milliseconds(1500));
    pbf_press_dpad(m_context, DPAD_DOWN, Milliseconds(100), Milliseconds(700));
    pbf_press_button(m_context, BUTTON_A, Milliseconds(100), Milliseconds(1000));
    pbf_press_dpad(m_context, DPAD_RIGHT, Milliseconds(100), Milliseconds(700));
    pbf_press_button(m_context, BUTTON_A, Milliseconds(100), Milliseconds(3000));
    m_context.wait_for_all_requests();
}


//  The keyboard and the controller of the computer play on while this exists,
//  as they do without a program.
class PlayByHand{
public:
    PlayByHand(GameConsole::ConsoleSystemSession& session)
        : m_session(session)
        , m_before(session.allow_commands_while_locked())
    {
        m_session.set_allow_commands_while_locked(true);
    }
    ~PlayByHand(){
        m_session.set_allow_commands_while_locked(m_before);
    }
    PlayByHand(const PlayByHand&) = delete;
    void operator=(const PlayByHand&) = delete;

private:
    GameConsole::ConsoleSystemSession& m_session;
    const bool m_before;
};

//  "Only read": what the program sees, in the log.
void write_screens(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    env.log("Only read: nothing is pressed. Stop the program when you have seen enough.", COLOR_BLUE);
    std::string last;
    PowerEggs eggs;
    while (true){
        const VideoSnapshot snapshot = env.console.video().snapshot();
        if (snapshot){
            const RaidersPicture picture = read_raiders_screen(*snapshot.frame);
            std::string text = std::string("On the screen: ") + raiders_screen_name(picture.screen) + ".";
            if (picture.screen == RaidersScreen::RAID){
                //  In steps of 10%, or the log fills up.
                text += " Power Eggs: " + std::to_string((int)(picture.eggs * 10 + 0.5) * 10) + "%.";
                if (eggs.see(picture.eggs)){
                    const std::optional<ChestLight> light = find_chest_light(*snapshot.frame);
                    text += light
                        ? " They were full. The light of the chest: at " +
                            std::to_string((int)(light->x * 10 + 0.5) * 10) + "% of the width."
                        : " They were full. No light of the chest.";
                }
            }else if (picture.screen == RaidersScreen::RAID_CARD){
                eggs = PowerEggs();
            }
            if (text != last){
                env.log(text);
                last = std::move(text);
            }
        }
        scope.wait_for(LOOK_EVERY);
    }
}

}


void RaidersDenFarmer::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    RaidersDenFarmer_Descriptor::Stats& stats = env.current_stats<RaidersDenFarmer_Descriptor::Stats>();

    if (ONLY_READ){
        const PlayByHand by_hand(m_session);
        write_screens(env, scope);
        return;
    }

    if (env.console.controller().controller_class() != ControllerClass::NintendoSwitch_ProController){
        throw UserSetupError(env.logger(), "The Den farmer plays a Pro Controller: pick that controller.");
    }
    const RaidersDen den = DEN;
    std::string own_macro;
    if (den == RaidersDen::OWN_ROUTE){
        own_macro = OWN_MACRO;
        if (own_macro.empty()){
            throw UserSetupError(env.logger(), "Record your route with Macro first, and fill in its name.");
        }
        //  Before the first raid, not in the middle of it.
        require_macro(env, own_macro);
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    DenRounds rounds(env, context, raiders_route(den), own_macro);

    //  So many rounds in a row without a chest: the gear or the den is wrong.
    const int MOST_WITHOUT_CHEST = 5;
    int without_chest = 0;

    const WallClock start = current_time();
    for (uint32_t round = 0; ROUNDS == 0 || round < ROUNDS; round++){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        rounds.go_to_raid_card();
        if (MINUTES != 0 && current_time() - start >= std::chrono::minutes((uint32_t)MINUTES)){
            env.log("The time is up.", COLOR_BLUE);
            break;
        }
        const WallClock round_start = current_time();
        env.log("Raid " + std::to_string(round + 1) + ".", COLOR_BLUE);
        RoundEnd end = RoundEnd::FAILED;
        if (rounds.enter_den()){
            end = rounds.play_den(Milliseconds((uint16_t)EXTRA_START_MS));
        }else{
            env.log("The raid did not start.", COLOR_ORANGE);
        }

        const std::string seconds = std::to_string(
            std::chrono::duration_cast<std::chrono::seconds>(current_time() - round_start).count()
        ) + " seconds";
        stats.rounds++;
        switch (end){
        case RoundEnd::CHEST:
            env.log("The treasure chest, after " + seconds + ".", COLOR_GREEN);
            stats.chests++;
            break;
        case RoundEnd::CRATES:
            env.log("Out with the crates, after " + seconds + ".", COLOR_GREEN);
            break;
        case RoundEnd::CHEST_MISSED:
            env.log("The Power Eggs were full, but the chest was not reached, after " + seconds + ".", COLOR_ORANGE);
            stats.missed++;
            break;
        case RoundEnd::FAILED:
            env.log("The Power Eggs did not get full, after " + seconds + ".", COLOR_ORANGE);
            stats.failed++;
            break;
        }
        env.update_stats();

        without_chest = end == RoundEnd::CHEST || end == RoundEnd::CRATES ? 0 : without_chest + 1;
        if (without_chest >= MOST_WITHOUT_CHEST){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                std::to_string(MOST_WITHOUT_CHEST) + " raids in a row without the treasure chest: check that the "
                    "route is the one of this den, and that your gear clears it.",
                env.console
            );
        }
    }

    //  Through the results of the last raid, so that it counts and is saved.
    rounds.go_to_raid_card();
    context.wait_for_all_requests();
    env.log("The raids are over.", COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}

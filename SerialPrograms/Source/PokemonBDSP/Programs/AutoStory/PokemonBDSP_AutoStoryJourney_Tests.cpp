/*  BDSP AutoStory - Journey Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Actions/PokemonBDSP_AutoStoryBicycle.h"
#include "Actions/PokemonBDSP_AutoStoryMart.h"
#include "Actions/PokemonBDSP_AutoStoryMenuSteps.h"
#include "Data/PokemonBDSP_AutoStoryTownMap.h"
#include "Detect/PokemonBDSP_AutoStoryChoiceMenu.h"
#include "Detect/PokemonBDSP_AutoStoryJourneyScreens.h"
#include "PokemonBDSP_AutoStoryJourney.h"
#include "PokemonBDSP_AutoStoryJourney_Tests.h"
#include "PokemonBDSP_AutoStoryProgress.h"
#include "PokemonBDSP_AutoStoryTable.h"
#include "Utils/PokemonBDSP_AutoStoryLocation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::Direction;


namespace{

using Check = std::function<std::string()>;     //  What is wrong, or "".

class Test_Journey : public UnitTest{
public:
    Test_Journey(const std::string& name, Check check)
        : UnitTest("PokemonBDSP::AutoStory - Journey steps: " + name)
        , m_check(std::move(check))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string wrong = m_check();
        if (!wrong.empty()){
            return wrong;
        }
        return true;
    }

private:
    Check m_check;
};


//
//  Args
//

std::optional<JourneyStepArgs> parsed(const std::string& action, const std::string& json){
    return parse_journey_args(action, parse_json(json).to_object_throw());
}
bool refused(const std::string& action, const std::string& json){
    try{
        parsed(action, json);
    }catch (const ParseException&){
        return true;
    }
    return false;
}

std::string check_args(){
    const std::optional<JourneyStepArgs> cut = parsed("field_move", R"({"move": "rock_climb", "direction": "west"})");
    if (!cut || std::get<FieldMoveArgs>(*cut).move != FieldMove::ROCK_CLIMB || std::get<FieldMoveArgs>(*cut).direction != Direction::WEST){
        return "field_move";
    }
    const std::optional<JourneyStepArgs> fly = parsed("fly", R"({"to": "SolaceonTown"})");
    if (!fly || std::get<FlyArgs>(*fly).to != "SolaceonTown"){
        return "fly";
    }
    const std::optional<JourneyStepArgs> buy = parsed("buy", R"({"items": [{"item": "super-potion", "quantity": 5}]})");
    if (!buy || std::get<BuyArgs>(*buy).items.size() != 1 || std::get<BuyArgs>(*buy).items[0].quantity != 5){
        return "buy";
    }
    const std::optional<JourneyStepArgs> second = parsed("choose", R"({"index": 1})");
    if (!second || std::get<ChooseArgs>(*second).index != 1){
        return "choose";
    }
    if (parsed("walk_to_door", "{}")){
        return "walk_to_door is no step of the journey";
    }
    if (!refused("field_move", R"({"move": "fly", "direction": "west"})")){
        return "an unknown hidden move was taken";
    }
    if (!refused("push", R"({"direction": "west", "tile": 2})")){
        return "an unknown key was taken";
    }
    return "";
}


//
//  Town Map
//

//  With "shift", every third place is a cell to the east of ours.
std::string name_at(const TownMapCell& cell, bool shift){
    size_t number = 0;
    for (const TownMapPlace& place : town_map_places()){
        const TownMapCell ours{cell.x - (shift && number++ % 3 == 0 ? 1 : 0), cell.y};
        if (place.closest(ours) == ours){
            return normalize_location_name(std::string(place.name));
        }
    }
    return "";
}

//  A cursor that does not always do as it is told.
struct FakeCursor{
    TownMapCell at;
    uint32_t lose_every = 0;    //  Loses one press in this many.
    std::mt19937 chance;

    void press(int dx, int dy){
        if (lose_every != 0 && chance() % lose_every == 0){
            return;
        }
        at.x = std::clamp(at.x + dx, 0, 28);
        at.y = std::clamp(at.y + dy, 5, 30);
    }
    void move(const TownMapSearch::Move& move){
        for (int c = 0; c < std::abs(move.right); c++){
            press(move.right < 0 ? -1 : 1, 0);
        }
        for (int c = 0; c < std::abs(move.down); c++){
            press(0, move.down < 0 ? -1 : 1);
        }
    }
};

struct Flight{
    const char* from;
    Pokemon::TilePos tile;
    const char* to;
};
//  The flights of the story (docs/BDSP-AUTOSTORY.md).
const Flight FLIGHTS[] = {
    {"ValorLakefront", {20, 20}, "SolaceonTown"},
    {"CelesticTown", {16, 16}, "HearthomeCity"},
    {"HearthomeCity", {30, 40}, "JubilifeCity"},
    {"CanalaveCity", {10, 30}, "PastoriaCity"},
    {"ValorLakefront", {20, 20}, "TwinleafTown"},
    {"VerityLakefront", {16, 16}, "CelesticTown"},
    {"AcuityLakefront", {30, 30}, "VeilstoneCity"},
    {"VeilstoneCity", {30, 40}, "HearthomeCity"},
    {"MtCoronetOutsideNorth", {20, 20}, "PastoriaCity"},
};

//  The cursor starts "off" cells from where the program thinks.
std::string fly_there(const Flight& flight, bool known, const TownMapCell& off, uint32_t lose_every, bool reads, bool shift = false){
    const TownMapPlace& target = *town_map_place(flight.to);
    const std::optional<TownMapCell> start = town_map_cell({.map = flight.from, .tiles = {flight.tile}, .facing = std::nullopt});
    if (!start){
        return std::format("{} has no cell", flight.from);
    }
    FakeCursor cursor{.at = {start->x + off.x, start->y + off.y}, .lose_every = lose_every, .chance = {}};
    cursor.chance.seed(lose_every + 1);
    TownMapSearch search(known ? start : std::nullopt, target);
    for (size_t look = 0; look < 100; look++){
        const TownMapSearch::Move move = search.next(reads ? name_at(cursor.at, shift) : UNREAD_LOCATION);
        if (move.kind == TownMapSearch::Move::Kind::GIVE_UP){
            return std::format("{} to {}: gave up at ({}, {})", flight.from, flight.to, cursor.at.x, cursor.at.y);
        }
        if (move.kind == TownMapSearch::Move::Kind::ARRIVED){
            if (reads ? name_at(cursor.at, shift) == normalize_location_name(std::string(target.name)) : target.closest(cursor.at) == cursor.at){
                return "";
            }
            return std::format("{} to {}: stopped at ({}, {})", flight.from, flight.to, cursor.at.x, cursor.at.y);
        }
        cursor.move(move);
    }
    return "never ends";
}

std::string check_town_map(){
    for (const Flight& flight : FLIGHTS){
        if (town_map_place(flight.to) == nullptr){
            return std::string(flight.to) + " is not on the map";
        }
        for (uint32_t lose_every : {0, 7, 4}){
            for (int x = -2; x <= 2; x++){
                for (int y = -2; y <= 2; y++){
                    for (bool shift : {false, true}){
                        if (shift && lose_every == 4){
                            continue;
                        }
                        const std::string wrong = fly_there(flight, true, {x, y}, lose_every, true, shift);
                        if (!wrong.empty()){
                            return std::format("{} (off by {}, {}; loses 1 press in {}; shift {})", wrong, x, y, lose_every, shift);
                        }
                    }
                }
            }
        }
        if (const std::string wrong = fly_there(flight, false, {0, 0}, 0, true); !wrong.empty()){
            return wrong + " (from an unknown place)";
        }
        if (const std::string wrong = fly_there(flight, true, {0, 0}, 0, false); !wrong.empty()){
            return wrong + " (without reading)";
        }
    }
    if (town_map_cell({.map = "OreburghGym", .tiles = {{5, 5}}, .facing = std::nullopt})){
        return "a gym has a cell";
    }
    return "";
}

std::string check_town_names(){
    for (const TownMapPlace& a : town_map_places()){
        for (const TownMapPlace& b : town_map_places()){
            const bool same = a.name == b.name;
            if (town_map_name_matches(normalize_location_name(std::string(a.name)), b.name) != same){
                return std::format("{} and {}", a.name, b.name);
            }
        }
    }
    if (town_map_name_matches("", "Route 201") || town_map_name_matches(UNREAD_LOCATION, "Route 201")){
        return "nothing read as Route 201";
    }
    return "";
}


//
//  Poke Mart
//

//  "So how many?" for a customer who can pay for "most".
int shopped(int wanted, int most, int lose_every, bool reads){
    QuantityPicker picker(wanted);
    int at = 1;
    for (int press = 1; press < 1000; press++){
        const QuantityPicker::Press next = picker.next(reads ? std::optional<int>(at) : std::nullopt);
        if (next == QuantityPicker::Press::DONE){
            return at;
        }
        if (lose_every != 0 && press % lose_every == 0){
            continue;
        }
        at += next == QuantityPicker::Press::UP ? 1 : -1;
        at = at > most ? 1 : at < 1 ? most : at;
    }
    return -1;
}

std::string check_quantity(){
    struct Case{
        int wanted;
        int most;
        int lose_every;
        bool reads;
        int bought;
    };
    const Case cases[] = {
        {1, 99, 0, true, 1},
        {5, 99, 0, true, 5},
        {30, 99, 0, true, 30},
        {5, 3, 0, true, 3},
        {5, 1, 0, true, 1},
        {12, 99, 3, true, 12},
        {8, 99, 0, false, 8},
    };
    for (const Case& c : cases){
        const int bought = shopped(c.wanted, c.most, c.lose_every, c.reads);
        if (bought != c.bought){
            return std::format("{} wanted, money for {}: {} and not {}", c.wanted, c.most, bought, c.bought);
        }
    }
    return "";
}


//
//  Pictures, drawn: shapes only.
//

void fill(ImageRGB32& image, double x, double y, double width, double height, uint32_t color){
    const size_t x1 = std::min(image.width(), (size_t)((x + width) * (double)image.width()));
    const size_t y1 = std::min(image.height(), (size_t)((y + height) * (double)image.height()));
    for (size_t py = (size_t)(y * (double)image.height()); py < y1; py++){
        for (size_t px = (size_t)(x * (double)image.width()); px < x1; px++){
            image.pixel(px, py) = color;
        }
    }
}
//  Grass with some darker tufts.
ImageRGB32 meadow(size_t width, size_t height){
    ImageRGB32 image(width, height);
    image.fill(0xff5a9c46);
    for (size_t c = 0; c < 400; c++){
        fill(image, (double)(c * 37 % 97) / 100, (double)(c * 53 % 89) / 90, 0.008, 0.006, 0xff2f6a2a);
    }
    return image;
}
void paste(ImageRGB32& image, const ImageViewRGB32& piece, size_t x, size_t y){
    for (size_t py = 0; py < piece.height(); py++){
        for (size_t px = 0; px < piece.width(); px++){
            const uint32_t pixel = piece.pixel(px, py);
            if ((pixel >> 24) > 127){
                image.pixel(x + px, y + py) = pixel;
            }
        }
    }
}
//  A menu of "entries" lines at (x, y), with the arrow at "selected". Its
//  lines' text is grey bars.
void draw_menu(ImageRGB32& image, double x, double y, size_t entries, size_t selected){
    constexpr double STEP = 0.060;
    constexpr double PAD = 0.018;
    fill(image, x - 0.004, y - 0.006, 0.208, PAD * 2 + STEP * (double)entries + 0.012, 0xff3c5078);
    fill(image, x, y, 0.200, PAD * 2 + STEP * (double)entries, 0xffffffff);
    for (size_t c = 0; c < entries; c++){
        fill(image, x + 0.040, y + PAD + STEP * ((double)c + 0.3), 0.10, STEP * 0.4, 0xff505050);
    }
    const ImageRGB32 arrow(RESOURCE_PATH() + "PokemonBDSP/SelectionArrow.png");
    const size_t height = (size_t)(0.034 * (double)image.height());
    const ImageRGB32 scaled = arrow.scale_to(arrow.width() * height / arrow.height(), height);
    paste(
        image, scaled,
        (size_t)((x + 0.012) * (double)image.width()),
        (size_t)((y + PAD + STEP * ((double)selected + 0.5)) * (double)image.height()) - height / 2
    );
}

std::string check_choice_menu(){
    for (const size_t height : {1080, 720}){
        const size_t width = height * 16 / 9;
        if (read_choice_menu(meadow(width, height))){
            return std::format("a menu in the grass at {}", height);
        }
        for (const double x : {0.14, 0.64, 0.71}){
            for (const size_t entries : {2, 3, 5}){
                for (size_t selected = 0; selected < entries; selected++){
                    ImageRGB32 image = meadow(width, height);
                    draw_menu(image, x, 0.30, entries, selected);
                    const std::optional<ChoiceMenu> menu = read_choice_menu(image);
                    if (!menu || menu->selected != selected){
                        return std::format(
                            "{} rows: entry {} of {} at x = {} read as {}",
                            height, selected, entries, x, menu ? std::to_string(menu->selected) : "no menu"
                        );
                    }
                }
            }
        }
        //  An arrow without a menu around it.
        ImageRGB32 bare = meadow(width, height);
        fill(bare, 0.60, 0.40, 0.05, 0.05, 0xffffffff);
        if (read_choice_menu(bare)){
            return "a white spot is a menu";
        }
    }
    if (menu_press(0, 2) != MenuPress::DOWN || menu_press(2, 0) != MenuPress::UP || menu_press(1, 1) != MenuPress::A){
        return "menu_press()";
    }
    return "";
}

std::string check_mart_list(){
    for (size_t row = 0; row < 8; row++){
        ImageRGB32 image(1920, 1080);
        image.fill(0xfff4f4f4);
        fill(image, 0.0, 0.0, 0.42, 1.0, 0xff4a78b0);
        const double y = 0.104 + 0.0778 * (double)row;
        fill(image, 0.427, y, 0.526, 0.006, 0xffe04038);
        fill(image, 0.427, y + 0.0718, 0.526, 0.006, 0xffe04038);
        fill(image, 0.427, y, 0.004, 0.0778, 0xffe04038);
        fill(image, 0.949, y, 0.004, 0.0778, 0xffe04038);
        const std::optional<ImageFloatBox> cursor = mart_cursor(image);
        if (!cursor || std::abs(cursor->y - y) > 0.005 || std::abs(cursor->height - 0.0778) > 0.006){
            return std::format("line {}: {}", row + 1, cursor ? std::to_string(cursor->y) : "no frame");
        }
        const ImageFloatBox name = mart_name_box(*cursor);
        if (name.y < y + 0.006 || name.y + name.height > y + 0.0718){
            return std::format("line {}: the name's box is on the frame", row + 1);
        }
    }
    if (mart_cursor(meadow(1920, 1080))){
        return "a list in the grass";
    }
    return "";
}

std::string check_hidden_move_band(){
    ImageRGB32 image = meadow(1920, 1080);
    if (hidden_move_band_showing(image)){
        return "a band in the grass";
    }
    //  Water over the whole width.
    fill(image, 0.0, 0.28, 1.0, 0.44, 0xff1f6ff2);
    if (hidden_move_band_showing(image)){
        return "water is a band";
    }
    fill(image, 0.0, 0.28, 1.0, 0.44, 0xff050812);
    for (double x : {0.02, 0.30, 0.62, 0.93}){
        fill(image, x, 0.36, 0.03, 0.20, 0xff1c3c78);
        fill(image, x, 0.60, 0.06, 0.004, 0xffffffff);
    }
    fill(image, 0.40, 0.30, 0.20, 0.40, 0xffb08050);
    if (!hidden_move_band_showing(image)){
        return "no band";
    }
    image.fill(0xff000000);
    return hidden_move_band_showing(image) ? "a black screen is a band" : "";
}

//
//  The program
//

std::string check_story_end(){
    if (bdsp_checkpoint_label("01.04", "Oreburgh Gym") != "01.04 Oreburgh Gym - Coal Badge"){
        return bdsp_checkpoint_label("01.04", "Oreburgh Gym");
    }
    if (bdsp_checkpoint_label("01.04", "Roark and the Coal Badge") != "01.04 Roark and the Coal Badge"){
        return "the badge is there twice";
    }
    if (bdsp_checkpoint_label("01.05", "Route 207") != "01.05 Route 207"){
        return "a badge for a route";
    }
    //  The game saves by itself in the Hall of Fame: nothing comes after it.
    const std::vector<StoryCheckpoint>& story = story_checkpoints();
    for (size_t c = 0; c + 1 < story.size(); c++){
        if (bdsp_ends_in_hall_of_fame(story[c].id)){
            return "the story goes on after the Hall of Fame";
        }
    }
    return "";
}

std::string check_ride(){
    int at = 0;
    std::vector<int> seen;
    for (size_t tries = 0; tries < 5; tries++){
        at += ride_sidestep(tries);
        seen.push_back(at);
    }
    return seen == std::vector<int>{1, -1, 2, -2, 3} ? "" : "the steps aside do not go out from the start";
}

}


void add_tests_AutoStory_Journey(UnitTestDatabase& database){
    database.add<Test_Journey>("the steps' args", check_args);
    database.add<Test_Journey>("the cursor finds every town", check_town_map);
    database.add<Test_Journey>("the towns' names", check_town_names);
    database.add<Test_Journey>("the number at the Poke Mart", check_quantity);
    database.add<Test_Journey>("menus with an arrow", check_choice_menu);
    database.add<Test_Journey>("the Poke Mart's list", check_mart_list);
    database.add<Test_Journey>("the band of a hidden move", check_hidden_move_band);
    database.add<Test_Journey>("the badges and the end of the story", check_story_end);
    database.add<Test_Journey>("passing someone on the Cycling Road", check_ride);
}



}
}
}

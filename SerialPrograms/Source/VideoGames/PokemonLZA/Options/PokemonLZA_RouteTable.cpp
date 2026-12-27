/*  PokemonLZA - Route Table
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "PokemonLZA_RouteTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


const EnumDropdownDatabase<RouteAction>& RouteAction_Database(){
    static const EnumDropdownDatabase<RouteAction> database({
        {RouteAction::FLY_TO,        "fly-to",        "Fast travel to"},
        {RouteAction::FLY_IN_PLACE,  "fly-in-place",  "Fast travel to where you are"},
        {RouteAction::RUN,           "run",           "Run"},
        {RouteAction::WALK,          "walk",          "Walk"},
        {RouteAction::ROLL,          "roll",          "Roll (once a second)"},
        {RouteAction::ENTER,         "enter",         "Stairs, elevator, warp pad, door or gate (A)"},
        {RouteAction::SIT_ON_BENCH,  "sit-on-bench",  "Sit on the bench (A)"},
        {RouteAction::CENTER_CAMERA, "center-camera", "Center the camera (L)"},
        {RouteAction::PRESS_BUTTON,  "press-button",  "Press a button"},
        {RouteAction::WAIT,          "wait",          "Wait"},
    });
    return database;
}

const EnumDropdownDatabase<RouteButton>& RouteButton_Database(){
    static const EnumDropdownDatabase<RouteButton> database({
        {RouteButton::A,          "a",          "A"},
        {RouteButton::B,          "b",          "B"},
        {RouteButton::X,          "x",          "X"},
        {RouteButton::Y,          "y",          "Y"},
        {RouteButton::L,          "l",          "L"},
        {RouteButton::R,          "r",          "R"},
        {RouteButton::ZL,         "zl",         "ZL"},
        {RouteButton::ZR,         "zr",         "ZR"},
        {RouteButton::PLUS,       "plus",       "+"},
        {RouteButton::DPAD_UP,    "dpad-up",    "D-pad up"},
        {RouteButton::DPAD_DOWN,  "dpad-down",  "D-pad down"},
        {RouteButton::DPAD_LEFT,  "dpad-left",  "D-pad left"},
        {RouteButton::DPAD_RIGHT, "dpad-right", "D-pad right"},
    });
    return database;
}

const EnumDropdownDatabase<Location>& RouteLocation_Database(){
    static const EnumDropdownDatabase<Location> database = []{
        EnumDropdownDatabase<Location> ret;
        for (const LocationItem& item : LOCATION_ENUM_MAPPINGS()){
            //  The portal of a Hyperspace is not in the list of the fast travel
            //  menu, and Wild Zone 20 is one name there with and without the
            //  distortion.
            if (item.location == Location::HYPERSPACE_ENTRY_POINT || item.location == Location::WILD_ZONE_20_WITH_DISTORTION){
                continue;
            }
            std::string name = get_location_name(item.slug).display_name();
            //  Two sewers and three battle zones go by the same name.
            if (std::any_of(LOCATION_ENUM_MAPPINGS().begin(), LOCATION_ENUM_MAPPINGS().end(), [&](const LocationItem& other){
                return other.location != Location::HYPERSPACE_ENTRY_POINT && other.slug != item.slug
                    && get_location_name(other.slug).display_name() == name;
            })){
                name += " " + item.slug.substr(item.slug.rfind('-') + 1);
            }
            ret.add(item.location, item.slug, std::move(name), true);
        }
        return ret;
    }();
    return database;
}


RouteStepCell::~RouteStepCell(){
    m_action.remove_listener(*this);
}
RouteStepCell::RouteStepCell(EnumDropdownCell<RouteAction>& action)
    : BatchOption(LockMode::LOCK_WHILE_RUNNING, true)
    , m_action(action)
    , text("", false)
    , location(RouteLocation_Database(), LockMode::LOCK_WHILE_RUNNING, Location::CENTRICO_PLAZA)
    , button(RouteButton_Database(), LockMode::LOCK_WHILE_RUNNING, RouteButton::A)
    , duration(
        "Duration (ms):", false,
        LockMode::LOCK_WHILE_RUNNING,
        0ms, 300000ms,
        "2000 ms"
    )
    , x("x: [left: -1.0, right: 1.0]", LockMode::LOCK_WHILE_RUNNING, 0, -1.0, 1.0)
    , y("y: [backward: -1.0, forward: 1.0]", LockMode::LOCK_WHILE_RUNNING, 0, -1.0, 1.0)
{
    PA_ADD_STATIC(text);
    PA_ADD_OPTION(location);
    PA_ADD_OPTION(button);
    PA_ADD_OPTION(duration);
    PA_ADD_OPTION(x);
    PA_ADD_OPTION(y);

    RouteStepCell::on_config_value_changed(this);
    action.add_listener(*this);
}
void RouteStepCell::set(const RouteStep& step){
    location.set(step.location);
    button.set(step.button);
    duration.set(std::to_string(step.duration.count()) + " ms");
    x.set(step.x);
    y.set(step.y);
}
void RouteStepCell::on_config_value_changed(void* object){
    const RouteAction action = m_action;
    const bool directed = action == RouteAction::RUN || action == RouteAction::WALK || action == RouteAction::ROLL
        || action == RouteAction::ENTER;
    const bool timed = directed || action == RouteAction::WAIT;
    const auto show = [](bool visible){
        return visible ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    };
    if (action == RouteAction::ENTER){
        text.set_text("Runs until the A button shows. 0 ms: you are there.");
    }
    text.set_visibility(show(action == RouteAction::ENTER));
    location.set_visibility(show(action == RouteAction::FLY_TO));
    button.set_visibility(show(action == RouteAction::PRESS_BUTTON));
    duration.set_visibility(show(timed));
    x.set_visibility(show(directed));
    y.set_visibility(show(directed));
}


RouteTableRow::RouteTableRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , action(RouteAction_Database(), LockMode::LOCK_WHILE_RUNNING, RouteAction::RUN)
    , parameters(action)
{
    parameters.y.set(1.0);
    PA_ADD_OPTION(action);
    PA_ADD_OPTION(parameters);
}
std::unique_ptr<EditableTableRow> RouteTableRow::clone() const{
    std::unique_ptr<RouteTableRow> ret(new RouteTableRow(parent()));
    ret->action.set(action);
    ret->parameters.location.set(parameters.location);
    ret->parameters.button.set(parameters.button);
    ret->parameters.duration.set(parameters.duration.current_text());
    ret->parameters.x.set(parameters.x);
    ret->parameters.y.set(parameters.y);
    return ret;
}
RouteStep RouteTableRow::snapshot() const{
    RouteStep ret;
    ret.action = action;
    switch (ret.action){
    case RouteAction::FLY_TO:
        ret.location = parameters.location;
        break;
    case RouteAction::RUN:
    case RouteAction::WALK:
    case RouteAction::ROLL:
    case RouteAction::ENTER:
        ret.x = parameters.x;
        ret.y = parameters.y;
        ret.duration = parameters.duration;
        break;
    case RouteAction::PRESS_BUTTON:
        ret.button = parameters.button;
        break;
    case RouteAction::WAIT:
        ret.duration = parameters.duration;
        break;
    case RouteAction::FLY_IN_PLACE:
    case RouteAction::SIT_ON_BENCH:
    case RouteAction::CENTER_CAMERA:
        break;
    }
    return ret;
}
void RouteTableRow::set(const RouteStep& step){
    action.set(step.action);
    parameters.set(step);
}
JsonValue RouteTableRow::to_json() const{
    JsonObject obj;
    obj["Action"] = action.to_json();
    switch (action){
    case RouteAction::FLY_TO:
        obj["Location"] = parameters.location.to_json();
        break;
    case RouteAction::RUN:
    case RouteAction::WALK:
    case RouteAction::ROLL:
    case RouteAction::ENTER:
        obj["DurationMs"] = parameters.duration.to_json();
        obj["X"] = parameters.x.to_json();
        obj["Y"] = parameters.y.to_json();
        break;
    case RouteAction::PRESS_BUTTON:
        obj["Button"] = parameters.button.to_json();
        break;
    case RouteAction::WAIT:
        obj["DurationMs"] = parameters.duration.to_json();
        break;
    case RouteAction::FLY_IN_PLACE:
    case RouteAction::SIT_ON_BENCH:
    case RouteAction::CENTER_CAMERA:
        break;
    }
    return obj;
}
void RouteTableRow::load_json(const JsonValue& json){
    const JsonObject* obj = json.to_object();
    if (obj == nullptr){
        return;
    }
    const auto load = [&](const char* key, ConfigOption& option){
        const JsonValue* value = obj->get_value(key);
        if (value != nullptr){
            option.load_json(*value);
        }
    };
    load("Action", action);
    load("Location", parameters.location);
    load("Button", parameters.button);
    load("DurationMs", parameters.duration);
    load("X", parameters.x);
    load("Y", parameters.y);
}


RouteTable::RouteTable(std::string label)
    : EditableTableOption_t<RouteTableRow>(
        std::move(label),
        LockMode::LOCK_WHILE_RUNNING,
        true,
        20
    )
{}
std::vector<RouteStep> RouteTable::snapshot() const{
    return EditableTableOption_t<RouteTableRow>::snapshot<RouteStep>();
}
void RouteTable::set_steps(const std::vector<RouteStep>& steps){
    clear();
    for (const RouteStep& step : steps){
        auto row = std::make_unique<RouteTableRow>(*this);
        row->set(step);
        append_row(std::move(row));
    }
}
std::vector<std::string> RouteTable::make_header() const{
    return std::vector<std::string>{
        "Action",
        "Parameters",
    };
}



}
}
}

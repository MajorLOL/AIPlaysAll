/*  PokemonLZA - Route Table
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  A route through the city that the player writes down step by step. Run by
 *  Programs/PokemonLZA_RouteRunner.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_RouteTable_H
#define PokemonAutomation_PokemonLZA_RouteTable_H

#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class RouteAction{
    FLY_TO,
    FLY_IN_PLACE,
    RUN,
    WALK,
    ROLL,
    ENTER,
    SIT_ON_BENCH,
    CENTER_CAMERA,
    PRESS_BUTTON,
    WAIT,
};
const EnumDropdownDatabase<RouteAction>& RouteAction_Database();

enum class RouteButton{
    A,
    B,
    X,
    Y,
    L,
    R,
    ZL,
    ZR,
    PLUS,
    DPAD_UP,
    DPAD_DOWN,
    DPAD_LEFT,
    DPAD_RIGHT,
};
const EnumDropdownDatabase<RouteButton>& RouteButton_Database();

//  The fast travel points, by the names of the game in English.
const EnumDropdownDatabase<Location>& RouteLocation_Database();


struct RouteStep{
    RouteAction action = RouteAction::WAIT;

    //  FLY_TO
    Location location = Location::CENTRICO_PLAZA;

    //  RUN, WALK, ROLL: where to, seen from the camera. ENTER: where to run
    //  until the A button shows.
    double x = 0;
    double y = 0;

    //  RUN, WALK, ROLL, WAIT; ENTER: 0 when the player stands there already.
    Milliseconds duration = Milliseconds(0);

    //  PRESS_BUTTON
    RouteButton button = RouteButton::A;

    bool operator==(const RouteStep&) const = default;
};


class RouteStepCell : public BatchOption, private ConfigOption::Listener{
public:
    ~RouteStepCell();
    explicit RouteStepCell(EnumDropdownCell<RouteAction>& action);

    void set(const RouteStep& step);

private:
    virtual void on_config_value_changed(void* object) override;

private:
    EnumDropdownCell<RouteAction>& m_action;

public:
    StaticTextOption text;
    EnumDropdownCell<Location> location;
    EnumDropdownCell<RouteButton> button;
    MillisecondsOption duration;
    FloatingPointOption x;
    FloatingPointOption y;
};


class RouteTableRow : public EditableTableRow{
public:
    explicit RouteTableRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    RouteStep snapshot() const;
    void set(const RouteStep& step);

    //  Only what the action uses.
    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;

public:
    EnumDropdownCell<RouteAction> action;
    RouteStepCell parameters;
};


class RouteTable : public EditableTableOption_t<RouteTableRow>{
public:
    explicit RouteTable(std::string label);

    std::vector<RouteStep> snapshot() const;

    //  Replaces every row.
    void set_steps(const std::vector<RouteStep>& steps);

    virtual std::vector<std::string> make_header() const override;
};



}
}
}
#endif

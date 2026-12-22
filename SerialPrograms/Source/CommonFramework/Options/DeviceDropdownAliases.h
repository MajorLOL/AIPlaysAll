/*  Device Dropdown Aliases
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_DeviceDropdownAliases_H
#define PokemonAutomation_DeviceDropdownAliases_H

#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/StringOption.h"

namespace PokemonAutomation{

enum class DeviceAliasType{
    SERIAL,
    VIDEO,
    AUDIO,
};

class DeviceAliasRow : public EditableTableRow{
public:
    DeviceAliasRow(EditableTableOption& parent);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    EnumDropdownCell<DeviceAliasType> category;
    StringCell device_id;
    StringCell device_name;
    StringCell alias;
};

class DeviceDropdownAliases : public EditableTableOption_t<DeviceAliasRow>{
public:
    DeviceDropdownAliases();

    virtual std::vector<std::string> make_header() const override;

    //  AIPlaysAll: the hidden rows are saved with the others.
    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;

    //  Records everything that is connected, and shows what this installation
    //  uses (AIPlaysAll_OwnDevices.h).
    void add_connected_devices();
    std::optional<std::string> lookup(DeviceAliasType category, const std::string& device_id) const;
    //  The alias, else the original name the table saw for the device the
    //  last time it was connected. std::nullopt when the table has neither.
    std::optional<std::string> known_name(DeviceAliasType category, const std::string& device_id) const;


    //  AIPlaysAll: the table shows only the rows of these devices (and rows
    //  without an ID, which are being filled in). The other rows are hidden,
    //  not removed: they keep their alias and name, lookup() and known_name()
    //  find them, and they come back when their device is shown again.
    using DeviceKey = std::pair<DeviceAliasType, std::string>;
    static DeviceKey device_key(DeviceAliasType category, std::string id);
    void show_only(std::set<DeviceKey> shown);

    void add_device(DeviceAliasType category, const std::string& id, const std::string& name);

private:
    static DeviceKey key_of(const DeviceAliasRow& row);
    //  The row of a device, the shown one first. Null: there is none.
    std::shared_ptr<const DeviceAliasRow> find(DeviceAliasType category, const std::string& device_id) const;
    std::set<DeviceKey> visible_keys() const;
    void apply_filter();

    mutable std::mutex m_hidden_lock;
    std::vector<std::shared_ptr<DeviceAliasRow>> m_hidden;
    //  What show_only() was given; nothing: every row is shown.
    std::optional<std::set<DeviceKey>> m_shown;
};

class DeviceAliasOptions : public BatchOption{
public:
    DeviceAliasOptions();

    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;

    void add_connected_devices();
    std::optional<std::string> lookup(DeviceAliasType category, const std::string& device_id) const;
    std::optional<std::string> known_name(DeviceAliasType category, const std::string& device_id) const;

private:
    DeviceDropdownAliases m_aliases;
};

//  Presentation only: never use this result for device selection or serialization.
//  Returns std::nullopt when no non-empty alias is configured.
//  Configured in Global Settings. Device IDs remain unchanged.
std::optional<std::string> device_dropdown_name(
    DeviceAliasType category,
    const std::string& device_id
);

//  Presentation only, for a saved device that is not connected: its alias, or
//  the name it had when the alias table last saw it connected.
std::optional<std::string> device_known_name(
    DeviceAliasType category,
    const std::string& device_id
);

//  What a device dropdown shows for a saved device that is not connected:
//  its known name (else its ID) and "(not connected)".
std::string missing_device_label(
    DeviceAliasType category,
    const std::string& device_id
);

}
#endif

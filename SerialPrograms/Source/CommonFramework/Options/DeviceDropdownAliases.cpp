/*  Device Dropdown Aliases
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/AudioPipeline/Backends/AudioDeviceInfo.h"
#include "CommonFramework/VideoPipeline/Backends/CameraImplementations.h"
#ifdef QT_SERIALPORT_LIB
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#endif
#include "AIPlaysAll/AIPlaysAll_OwnDevices.h"
#include "DeviceDropdownAliases.h"

namespace PokemonAutomation{
namespace{

const EnumDropdownDatabase<DeviceAliasType>& categories(){
    static const EnumDropdownDatabase<DeviceAliasType> database{
        {DeviceAliasType::SERIAL, "Serial", "Serial"},
        {DeviceAliasType::VIDEO, "Video", "Video"},
        {DeviceAliasType::AUDIO, "Audio", "Audio"},
    };
    return database;
}

}

DeviceAliasRow::DeviceAliasRow(EditableTableOption& parent)
    : EditableTableRow(parent)
    , category(categories(), LockMode::UNLOCK_WHILE_RUNNING, DeviceAliasType::VIDEO)
    , device_id(false, LockMode::UNLOCK_WHILE_RUNNING, "", "Device ID")
    , device_name(false, LockMode::READ_ONLY, "", "")
    , alias(false, LockMode::UNLOCK_WHILE_RUNNING, "", "Use original name")
{
    PA_ADD_OPTION(category);
    PA_ADD_OPTION(device_id);
    PA_ADD_OPTION(device_name);
    PA_ADD_OPTION(alias);
}

std::unique_ptr<EditableTableRow> DeviceAliasRow::clone() const{
    auto row = std::make_unique<DeviceAliasRow>(parent());
    row->category.set(category);
    row->device_id.set(device_id);
    row->device_name.set(device_name);
    row->alias.set(alias);
    return row;
}

DeviceDropdownAliases::DeviceDropdownAliases()
    : EditableTableOption_t<DeviceAliasRow>(
        "<b>Device Aliases:</b><br>"
        "Choose names for what this installation uses: its board or phone, its capture card and the sound of that. "
        "They are added when Global Settings opens. Devices of other installations are not listed; "
        "a name they were given here is kept.<br>"
        "An empty alias uses the original name.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true,
        10
    )
{}

std::vector<std::string> DeviceDropdownAliases::make_header() const{
    return {"Device Type", "Device ID", "Original Name", "Alias"};
}

DeviceDropdownAliases::DeviceKey DeviceDropdownAliases::device_key(DeviceAliasType category, std::string id){
    if (category == DeviceAliasType::SERIAL){
        //  "COM4" and "com4" are one port.
        for (char& ch : id){
            if (ch >= 'a' && ch <= 'z'){
                ch = (char)(ch - 'a' + 'A');
            }
        }
    }
    return {category, std::move(id)};
}
DeviceDropdownAliases::DeviceKey DeviceDropdownAliases::key_of(const DeviceAliasRow& row){
    return device_key(row.category, row.device_id);
}

std::set<DeviceDropdownAliases::DeviceKey> DeviceDropdownAliases::visible_keys() const{
    std::set<DeviceKey> keys;
    for (const std::shared_ptr<EditableTableRow>& row : current_refs()){
        keys.insert(key_of(static_cast<const DeviceAliasRow&>(*row)));
    }
    return keys;
}

std::shared_ptr<const DeviceAliasRow> DeviceDropdownAliases::find(DeviceAliasType category, const std::string& device_id) const{
    const DeviceKey key = device_key(category, device_id);
    for (const std::shared_ptr<EditableTableRow>& item : current_refs()){
        std::shared_ptr<const DeviceAliasRow> row = std::static_pointer_cast<const DeviceAliasRow>(item);
        if (key_of(*row) == key){
            return row;
        }
    }
    std::lock_guard<std::mutex> lg(m_hidden_lock);
    for (const std::shared_ptr<DeviceAliasRow>& row : m_hidden){
        if (key_of(*row) == key){
            return row;
        }
    }
    return nullptr;
}

std::optional<std::string> DeviceDropdownAliases::lookup(DeviceAliasType category, const std::string& device_id) const{
    const std::shared_ptr<const DeviceAliasRow> row = find(category, device_id);
    if (row == nullptr){
        return std::nullopt;
    }
    std::string alias = row->alias;
    return alias.empty() ? std::nullopt : std::optional<std::string>(std::move(alias));
}

std::optional<std::string> DeviceDropdownAliases::known_name(DeviceAliasType category, const std::string& device_id) const{
    const std::shared_ptr<const DeviceAliasRow> row = find(category, device_id);
    if (row == nullptr){
        return std::nullopt;
    }
    std::string name = row->alias;
    if (name.empty()){
        name = row->device_name;
    }
    return name.empty() ? std::nullopt : std::optional<std::string>(std::move(name));
}

JsonValue DeviceDropdownAliases::to_json() const{
    JsonValue json = EditableTableOption::to_json();
    JsonArray* array = json.to_array();
    if (array == nullptr){
        return json;
    }
    const std::set<DeviceKey> visible = visible_keys();
    std::lock_guard<std::mutex> lg(m_hidden_lock);
    for (const std::shared_ptr<DeviceAliasRow>& row : m_hidden){
        //  A row that was added by hand for the same device goes first.
        if (visible.find(key_of(*row)) == visible.end()){
            array->push_back(row->to_json());
        }
    }
    return json;
}
void DeviceDropdownAliases::load_json(const JsonValue& json){
    EditableTableOption::load_json(json);
    //  "Load Table" while the settings are open: the same devices stay shown.
    apply_filter();
}

void DeviceDropdownAliases::show_only(std::set<DeviceKey> shown){
    {
        std::lock_guard<std::mutex> lg(m_hidden_lock);
        m_shown = std::move(shown);
    }
    apply_filter();
}

void DeviceDropdownAliases::apply_filter(){
    //  The rows are taken out and put in outside of the lock: that calls the
    //  listeners of the table.
    std::vector<std::shared_ptr<EditableTableRow>> hide;
    std::vector<std::unique_ptr<EditableTableRow>> show;
    {
        const std::vector<std::shared_ptr<EditableTableRow>> rows = current_refs();
        std::lock_guard<std::mutex> lg(m_hidden_lock);
        if (!m_shown){
            return;
        }

        //  A row of the table replaces a hidden one of the same device.
        std::set<DeviceKey> in_table;
        for (const std::shared_ptr<EditableTableRow>& row : rows){
            in_table.insert(key_of(static_cast<const DeviceAliasRow&>(*row)));
        }
        std::vector<std::shared_ptr<DeviceAliasRow>> hidden;
        for (std::shared_ptr<DeviceAliasRow>& row : m_hidden){
            const DeviceKey key = key_of(*row);
            if (in_table.find(key) != in_table.end()){
                continue;
            }
            if (m_shown->find(key) != m_shown->end()){
                show.emplace_back(row->clone());
            }else{
                hidden.emplace_back(std::move(row));
            }
        }

        std::set<DeviceKey> done;
        for (const std::shared_ptr<EditableTableRow>& item : rows){
            std::shared_ptr<DeviceAliasRow> row = std::static_pointer_cast<DeviceAliasRow>(item);
            const DeviceKey key = key_of(*row);
            if (key.second.empty() || m_shown->find(key) != m_shown->end()){
                continue;
            }
            hide.emplace_back(item);
            //  Two rows of one device: the first is the one that counts.
            if (done.insert(key).second){
                hidden.emplace_back(std::move(row));
            }
        }
        m_hidden = std::move(hidden);
    }
    for (const std::shared_ptr<EditableTableRow>& row : hide){
        remove_row(*row);
    }
    for (std::unique_ptr<EditableTableRow>& row : show){
        append_row(std::move(row));
    }
}

void DeviceDropdownAliases::add_device(DeviceAliasType category, const std::string& id, const std::string& name){
    const DeviceKey key = device_key(category, id);
    bool found = false;
    run_on_all_rows([&](DeviceAliasRow& row){
        if (key_of(row) != key){
            return false;
        }
        row.device_name.set(name);
        found = true;
        return true;
    });
    if (found){
        return;
    }
    {
        std::lock_guard<std::mutex> lg(m_hidden_lock);
        for (const std::shared_ptr<DeviceAliasRow>& row : m_hidden){
            if (key_of(*row) == key){
                row->device_name.set(name);
                return;
            }
        }
    }
    auto row = std::make_unique<DeviceAliasRow>(*this);
    row->category.set(category);
    row->device_id.set(id);
    row->device_name.set(name);
    append_row(std::move(row));
}

void DeviceDropdownAliases::add_connected_devices(){
#ifdef QT_SERIALPORT_LIB
    for (const QSerialPortInfo& info : SerialPortPoller::instance().ports()){
        add_device(DeviceAliasType::SERIAL, info.portName().toStdString(), info.description().toStdString());
    }
#endif
    for (const CameraInfo& info : get_all_cameras()){
        add_device(DeviceAliasType::VIDEO, info.device_name(), get_camera_name(info));
    }
    for (const AudioDeviceInfo& info : AudioDeviceInfo::all_input_devices()){
        add_device(DeviceAliasType::AUDIO, info.device_name(), info.original_name());
    }
    for (const AudioDeviceInfo& info : AudioDeviceInfo::all_output_devices()){
        add_device(DeviceAliasType::AUDIO, info.device_name(), info.original_name());
    }

    const AIPlaysAll::OwnDevices own = AIPlaysAll::own_devices();
    std::set<DeviceKey> shown;
    for (const std::string& id : own.boards){
        shown.insert(device_key(DeviceAliasType::SERIAL, id));
    }
    for (const std::string& id : own.cards){
        shown.insert(device_key(DeviceAliasType::VIDEO, id));
    }
    for (const std::string& id : own.sounds){
        shown.insert(device_key(DeviceAliasType::AUDIO, id));
    }
    show_only(std::move(shown));
}

DeviceAliasOptions::DeviceAliasOptions()
    : BatchOption(LockMode::UNLOCK_WHILE_RUNNING, false)
{
    PA_ADD_OPTION(m_aliases);
}

JsonValue DeviceAliasOptions::to_json() const{
    return m_aliases.to_json();
}
void DeviceAliasOptions::load_json(const JsonValue& json){
    m_aliases.load_json(json);
}

void DeviceAliasOptions::add_connected_devices(){
    m_aliases.add_connected_devices();
}
std::optional<std::string> DeviceAliasOptions::lookup(DeviceAliasType category, const std::string& device_id) const{
    return m_aliases.lookup(category, device_id);
}

std::optional<std::string> DeviceAliasOptions::known_name(DeviceAliasType category, const std::string& device_id) const{
    return m_aliases.known_name(category, device_id);
}

std::optional<std::string> device_dropdown_name(DeviceAliasType category, const std::string& device_id){
    return GlobalSettings::instance().DEVICE_ALIASES->lookup(category, device_id);
}
std::optional<std::string> device_known_name(DeviceAliasType category, const std::string& device_id){
    return GlobalSettings::instance().DEVICE_ALIASES->known_name(category, device_id);
}
std::string missing_device_label(DeviceAliasType category, const std::string& device_id){
    std::optional<std::string> name = device_known_name(category, device_id);
    return (name ? *name : device_id) + " (not connected)";
}

}

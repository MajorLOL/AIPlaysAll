/*  Story Range Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <utility>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon_StoryRangeOptions.h"

namespace PokemonAutomation{
namespace Pokemon{

namespace{

//  PA_ADD_OPTION()'s names of the two.
constexpr const char* START_KEY = "START_CHECKPOINT";
constexpr const char* END_KEY = "END_CHECKPOINT";

} // namespace


StoryRangeOptions::Missing::Missing(StringSelectOption& option)
    : m_option(option)
{
    m_option.add_listener(*this);
}
StoryRangeOptions::Missing::~Missing(){
    m_option.remove_listener(*this);
}
std::string StoryRangeOptions::Missing::slug() const{
    ReadSpinLock lg(m_lock);
    return m_slug;
}
void StoryRangeOptions::Missing::load(const JsonValue* json){
    const std::string* slug = json == nullptr ? nullptr : json->to_string();
    if (slug == nullptr){
        return;
    }
    const bool known = m_option.database()->search_index_by_slug(*slug) != (size_t)0 - 1;
    WriteSpinLock lg(m_lock);
    m_slug = known ? std::string() : *slug;
}
void StoryRangeOptions::Missing::on_config_value_changed(void*){
    WriteSpinLock lg(m_lock);
    m_slug.clear();
}


StoryRangeOptions::DropdownLabels StoryRangeOptions::default_labels(){
    return DropdownLabels{
        .start = "<b>Start checkpoint:</b><br>The program starts from this checkpoint's save.",
        .end = "<b>End checkpoint:</b><br>The program stops after this checkpoint.",
    };
}

StoryRangeOptions::StoryRangeOptions(
    std::string_view label,
    std::shared_ptr<const StringSelectDatabase> checkpoints,
    LockMode end_lock,
    DropdownLabels labels
)
    : GroupOption(std::string(label), LockMode::LOCK_WHILE_RUNNING)
    , START_CHECKPOINT(
        std::move(labels.start),
        checkpoints,
        LockMode::LOCK_WHILE_RUNNING,
        /*default_index=*/0
    )
    , END_CHECKPOINT(
        std::move(labels.end),
        checkpoints,
        end_lock,
        /*default_index=*/checkpoints->size() == 0 ? 0 : checkpoints->size() - 1
    )
    , m_missing_start(START_CHECKPOINT)
    , m_missing_end(END_CHECKPOINT)
{
    PA_ADD_OPTION(START_CHECKPOINT);
    PA_ADD_OPTION(END_CHECKPOINT);
}

size_t StoryRangeOptions::start_index() const{
    return START_CHECKPOINT.index();
}

size_t StoryRangeOptions::end_index() const{
    return END_CHECKPOINT.index();
}

std::string StoryRangeOptions::check_validity() const{
    if (start_index() > end_index()){
        return "The start checkpoint comes after the end checkpoint.";
    }
    return GroupOption::check_validity();
}

std::string StoryRangeOptions::missing_checkpoint() const{
    const std::string start = m_missing_start.slug();
    return start.empty() ? m_missing_end.slug() : start;
}

JsonValue StoryRangeOptions::to_json() const{
    JsonValue json = GroupOption::to_json();
    if (JsonObject* object = json.to_object()){
        if (std::string start = m_missing_start.slug(); !start.empty()){
            (*object)[START_KEY] = std::move(start);
        }
        if (std::string end = m_missing_end.slug(); !end.empty()){
            (*object)[END_KEY] = std::move(end);
        }
    }
    return json;
}

void StoryRangeOptions::load_json(const JsonValue& json){
    GroupOption::load_json(json);
    if (const JsonObject* object = json.to_object()){
        m_missing_start.load(object->get_value(START_KEY));
        m_missing_end.load(object->get_value(END_KEY));
    }
}



} // namespace Pokemon
} // namespace PokemonAutomation

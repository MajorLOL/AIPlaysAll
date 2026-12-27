/*  AIPlaysAll AI Plays: Trials Table
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The option with the AIs to compare (ClaudePlays_Trials.h): a row for each,
 *  with its service and, for a service with many models, the model.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_TrialsTable_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_TrialsTable_H

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll/Assistant/Assistant_Play.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


enum class TrialAi{
    CLAUDE_HAIKU,
    CLAUDE_SONNET,
    CLAUDE_OPUS,
    CLAUDE_FABLE,
    OPENAI,
    CHATGPT,
    OPENROUTER,
    LOCAL,
};


class TrialAiRow : public EditableTableRow, private ConfigOption::Listener{
public:
    ~TrialAiRow();
    explicit TrialAiRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;
    Assistant::PlayAi snapshot() const;
    //  The model has a cell only for a service with more than one.
    virtual void on_config_value_changed(void* object) override;

    EnumDropdownCell<TrialAi> ai;
    StringCell model;
};

class TrialAiTable : public EditableTableOption_t<TrialAiRow>{
public:
    TrialAiTable();
    virtual std::vector<std::string> make_header() const override;

    std::vector<Assistant::PlayAi> ais() const;

private:
    std::vector<std::unique_ptr<EditableTableRow>> make_defaults();
};


}
}
}
#endif

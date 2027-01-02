/*  AIPlaysAll AI Plays: Trials Table
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "AIPlaysAll/Assistant/Assistant_AiService.h"
#include "AIPlaysAll/Assistant/Assistant_Models.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_TrialsTable.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


using Assistant::AiService;
using Assistant::PlayAi;


namespace{

//  "Claude Haiku 5.5"
std::string name_of(Model model){
    const std::string id = model_id(model);
    for (const Assistant::Models::Spec& spec : Assistant::Models::ALL){
        if (id == spec.id){
            return spec.name;
        }
    }
    return id;
}

const EnumDropdownDatabase<TrialAi>& ai_database(){
    static const EnumDropdownDatabase<TrialAi> database({
        {TrialAi::CLAUDE_HAIKU,     "claude-haiku",     name_of(Model::HAIKU)},
        {TrialAi::CLAUDE_SONNET,    "claude-sonnet",    name_of(Model::SONNET)},
        {TrialAi::CLAUDE_OPUS,      "claude-opus",      name_of(Model::OPUS)},
        {TrialAi::CLAUDE_FABLE,     "claude-fable",     name_of(Model::FABLE)},
        {TrialAi::OPENAI,           "openai",           "OpenAI: GPT, with a key of OpenAI"},
        {TrialAi::CHATGPT,          "chatgpt",          "ChatGPT: GPT, on your ChatGPT plan"},
        {TrialAi::OPENROUTER,       "openrouter",       "OpenRouter: GPT, Gemini and nearly every other AI"},
        {TrialAi::LOCAL,            "local",            "A local model (Ollama, LM Studio, llama.cpp...)"},
    });
    return database;
}

bool has_model(TrialAi ai){
    switch (ai){
    case TrialAi::CLAUDE_HAIKU:
    case TrialAi::CLAUDE_SONNET:
    case TrialAi::CLAUDE_OPUS:
    case TrialAi::CLAUDE_FABLE:
        return false;
    case TrialAi::OPENAI:
    case TrialAi::CHATGPT:
    case TrialAi::OPENROUTER:
    case TrialAi::LOCAL:
        break;
    }
    return true;
}

}   //  namespace


TrialAiRow::~TrialAiRow(){
    ai.remove_listener(*this);
}
TrialAiRow::TrialAiRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , ai(ai_database(), LockMode::LOCK_WHILE_RUNNING, TrialAi::CLAUDE_HAIKU)
    , model(false, LockMode::LOCK_WHILE_RUNNING, "", "the one in the settings")
{
    PA_ADD_OPTION(ai);
    PA_ADD_OPTION(model);

    TrialAiRow::on_config_value_changed(this);
    ai.add_listener(*this);
}
void TrialAiRow::on_config_value_changed(void*){
    model.set_visibility(has_model(ai) ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}
std::unique_ptr<EditableTableRow> TrialAiRow::clone() const{
    std::unique_ptr<TrialAiRow> ret(new TrialAiRow(parent()));
    ret->ai.set(ai);
    ret->model.set(model);
    return ret;
}
PlayAi TrialAiRow::snapshot() const{
    switch ((TrialAi)ai){
    case TrialAi::CLAUDE_HAIKU:     return PlayAi{AiService::CLAUDE, model_id(Model::HAIKU)};
    case TrialAi::CLAUDE_SONNET:    return PlayAi{AiService::CLAUDE, model_id(Model::SONNET)};
    case TrialAi::CLAUDE_OPUS:      return PlayAi{AiService::CLAUDE, model_id(Model::OPUS)};
    case TrialAi::CLAUDE_FABLE:     return PlayAi{AiService::CLAUDE, model_id(Model::FABLE)};
    case TrialAi::OPENAI:           return PlayAi{AiService::OPENAI, trimmed(model)};
    case TrialAi::CHATGPT:          return PlayAi{AiService::CHATGPT, trimmed(model)};
    case TrialAi::OPENROUTER:       return PlayAi{AiService::OPENROUTER, trimmed(model)};
    case TrialAi::LOCAL:            return PlayAi{AiService::LOCAL, trimmed(model)};
    }
    return PlayAi{};
}


TrialAiTable::TrialAiTable()
    : EditableTableOption_t<TrialAiRow>(
        "<b>The AIs to compare:</b><br>"
        "One row for each. Every AI needs its own key or sign-in: connect them under AI services, in the settings of the "
        "panel \"AI Assistant\" (find it with \"Say what you want\"). It does not matter which one you chose there to play.<br>"
        "<b>Model</b>: as the service names it, for example <i>openai/gpt-6-luna</i> at OpenRouter. Empty: the one that "
        "you chose for that service in the settings.",
        LockMode::LOCK_WHILE_RUNNING,
        make_defaults()
    )
{}
std::vector<std::unique_ptr<EditableTableRow>> TrialAiTable::make_defaults(){
    std::vector<std::unique_ptr<EditableTableRow>> ret;
    for (TrialAi each : {TrialAi::CLAUDE_HAIKU, TrialAi::CLAUDE_SONNET}){
        std::unique_ptr<TrialAiRow> row(new TrialAiRow(*this));
        row->ai.set(each);
        ret.emplace_back(std::move(row));
    }
    return ret;
}
std::vector<std::string> TrialAiTable::make_header() const{
    return {"AI", "Model"};
}
std::vector<PlayAi> TrialAiTable::ais() const{
    return snapshot<PlayAi>();
}


}
}
}

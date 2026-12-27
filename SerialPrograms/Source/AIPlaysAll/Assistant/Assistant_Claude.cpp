/*  AIPlaysAll Assistant: Claude API
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>
#include <QByteArrayList>
#include <QCryptographicHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonValue>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_ChatGpt.h"
#include "Assistant_Claude.h"
#include "Assistant_Models.h"
#include "Assistant_OpenAi.h"
#include "Assistant_OpenRouter.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const API_MESSAGES = "https://api.anthropic.com/v1/messages";
const char* const API_MODELS = "https://api.anthropic.com/v1/models?limit=1000";
//  The version this was written against, and the one before it (which the
//  API still takes) for an API that does not know the newer one.
const char* const API_VERSION = "2026-10-21";
const char* const API_VERSION_BEFORE = "2023-06-01";

//  The path after the address of another service.
const char* const MESSAGES_PATH = "/v1/messages";
//  A local model's server: its list of models, and the key sent when the user
//  has none (Ollama and llama.cpp's server want a key in the request but do
//  not check it unless they are set up to).
const char* const LOCAL_MODELS_PATH = "/v1/models";
const char* const LOCAL_STAND_IN_KEY = "local";
//  A model on the user's own computer can take minutes before its first
//  word: it loads, and reads the whole conversation (pictures too) on a
//  graphics card or even the processor.
const int LOCAL_IDLE_TIMEOUT_MS = 600000;
const int OPENAI_IDLE_TIMEOUT_MS = 300000;
//  The least that a model which thinks before it answers may write.
const int LEAST_TOKENS_THINKING = 4096;

//  A request for the notes between the tool calls (Models::NOTES_IN_THINKING)
//  names this beta of the API.
const char* const NOTES_BETA = "thinking-display-updates-2026-08-18";
//  The API keeps a conversation (see MessageThread).
const char* const THREADS_BETA = "message-threads-2026-08-12";
//  The API's own words in place of a note, in an answer that was cut off.
const char* const CUT_OFF_NOTE = "This part of the response was interrupted before it finished.";

//  How often a request is sent at most, and how long to wait before the
//  second, third and fourth time.
const int MAX_TRIES = 4;
const int RETRY_WAIT_MS[] = {2000, 6000, 15000};
//  A wait the API asks for that is longer than this is not waited out: the
//  user is told instead.
const int LONGEST_WAIT_MS = 90000;


qint64 token_count(const QJsonValue& value){
    return value.isDouble() ? (qint64)value.toDouble() : 0;
}

QString tokens_text(qint64 tokens){
    if (tokens < 1000){
        return QString::number(tokens) + (tokens == 1 ? " token" : " tokens");
    }
    if (tokens < 1000000){
        return QString::number((double)tokens / 1000.0, 'f', tokens < 100000 ? 1 : 0) + "k tokens";
    }
    return QString::number((double)tokens / 1000000.0, 'f', 2) + "M tokens";
}

}



void Usage::add(const Usage& other){
    input += other.input;
    cache_write += other.cache_write;
    cache_read += other.cache_read;
    output += other.output;
    requests += other.requests;
    sent += other.sent;
    cost_usd += other.cost_usd;
    cost_known = cost_known && other.cost_known;
}


bool estimate_cost(
    const QString& model,
    qint64 input, qint64 cache_write, qint64 cache_read, qint64 output,
    double& usd
){
    //  The prices are in Assistant_Models.h.
    //  ("claude-haiku-4-5-20251001": without its date.)
    static const QRegularExpression DATE("-\\d{8}$");
    const QString version = QString(model).remove(DATE);
    for (const Models::OlderPrice& older : Models::OLDER){
        if (version == QLatin1String(older.id)){
            usd = (
                (double)input * older.input +
                (double)cache_write * older.input * 1.25 +
                (double)cache_read * older.input * older.cache_read_factor +
                (double)output * older.output
            ) / 1000000.0;
            return true;
        }
    }
    QString priced = model;
    for (const Models::Earlier& earlier : Models::EARLIER){
        if (model.startsWith(QLatin1String(earlier.id))){
            priced = QLatin1String(earlier.now);
        }
    }
    const Models::Spec* price = nullptr;
    for (const Models::Spec& spec : Models::ALL){
        if (priced.startsWith(QLatin1String(spec.id))){
            price = &spec;
            break;
        }
    }
    if (price == nullptr && priced.startsWith("claude-")){
        //  Another version than the ones known here: its line, or else the most
        //  expensive one.
        for (const Models::Spec& spec : Models::ALL){
            if (priced.startsWith(QString("claude-") + spec.line) ||
                (spec.also_line != nullptr && priced.startsWith(QString("claude-") + spec.also_line))
            ){
                price = &spec;
                break;
            }
        }
        if (price == nullptr){
            price = std::max_element(
                std::begin(Models::ALL), std::end(Models::ALL),
                [](const Models::Spec& a, const Models::Spec& b){ return a.output < b.output; }
            );
        }
    }
    if (price == nullptr){
        usd = 0;
        return false;
    }
    double factor = 1.0;
    //  (Haiku 5.5 costs five times as much for a request that sends more
    //  than 100,000 tokens.)
    if (price->long_tokens > 0 && input + cache_write + cache_read > price->long_tokens){
        factor = price->long_factor;
    }
    usd = factor * (
        (double)input * price->input +
        (double)cache_write * price->input * 1.25 +
        (double)cache_read * price->input * price->cache_read_factor +
        (double)output * price->output
    ) / 1000000.0;
    return true;
}

QString usage_text(const Usage& usage){
    QString text = tokens_text(usage.tokens());
    if (usage.requests == 0){
        return text;
    }
    if (!usage.cost_known){
        return text + tr_ui(", price not known");
    }
    if (usage.cost_usd < 0.005){
        return text + tr_ui(", less than $0.01");
    }
    return text + tr_ui(", about $%1").arg(QString::number(usage.cost_usd, 'f', 2));
}


const std::vector<ModelChoice>& known_models(){
    static const std::vector<ModelChoice> MODELS = []{
        std::vector<ModelChoice> out;
        for (const Models::Spec& spec : Models::ALL){
            out.push_back({spec.id, spec.name, spec.line});
        }
        return out;
    }();
    return MODELS;
}

QString model_hint(const QString& model){
    for (const Models::Spec& spec : Models::ALL){
        if (model.startsWith(QString("claude-") + spec.line) ||
            (spec.also_line != nullptr && model.startsWith(QString("claude-") + spec.also_line))
        ){
            return spec.hint;
        }
    }
    return QString();
}



//  The stream.

namespace{

//  The name of a call of a tool, with only what Claude takes in one: some models
//  write "functions.look:0", and the conversation can go on with Claude.
QString clean_call_id(QString id){
    for (QChar& c : id){
        const char16_t code = c.unicode();
        const bool fine =
            (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9') ||
            code == '_' || code == '-';
        if (!fine){
            c = QChar('_');
        }
    }
    return id;
}

//  What an error says. OpenRouter only passes on that the maker of the AI
//  reported one; what the maker said comes next to it.
QString error_message_of(const QJsonObject& error){
    const QString message = error.value("message").toString();
    const QJsonObject metadata = error.value("metadata").toObject();
    const QString raw = metadata.value("raw").toString();
    if (raw.isEmpty()){
        return message;
    }
    const QJsonValue inner = QJsonDocument::fromJson(raw.toUtf8()).object().value("error");
    QString said = inner.isString() ? inner.toString() : inner.toObject().value("message").toString();
    if (said.isEmpty()){
        said = raw;
    }
    const QString maker = metadata.value("provider_name").toString();
    return (maker.isEmpty() ? message : maker) + ": " + said.simplified().left(400);
}

}

MessageStream::Block& MessageStream::block_at(int index){
    if (index < 0){
        index = 0;
    }
    //  (An index far out of range cannot come from the API: its blocks are
    //  numbered from 0 without gaps.)
    if (index > 4096){
        index = 4096;
    }
    if ((size_t)index >= m_blocks.size()){
        m_blocks.resize((size_t)index + 1);
    }
    return m_blocks[(size_t)index];
}

void MessageStream::feed(const QByteArray& piece){
    m_buffer += piece;
    qsizetype position = 0;
    while (true){
        const qsizetype end = m_buffer.indexOf('\n', position);
        if (end < 0){
            break;
        }
        QByteArray line = m_buffer.mid(position, end - position);
        position = end + 1;
        if (line.endsWith('\r')){
            line.chop(1);
        }
        handle_line(line);
    }
    m_buffer.remove(0, position);
}

void MessageStream::finish(){
    if (!m_buffer.isEmpty()){
        QByteArray line = m_buffer;
        m_buffer.clear();
        if (line.endsWith('\r')){
            line.chop(1);
        }
        handle_line(line);
    }
    //  An event without the empty line after it.
    handle_line(QByteArray());
    //  Blocks of an answer that broke off: what came in of them.
    for (Block& block : m_blocks){
        if (block.present && !block.closed){
            close_block(block);
        }
    }
}

void MessageStream::handle_line(const QByteArray& line){
    if (line.isEmpty()){
        //  The end of an event.
        if (m_event_has_data || !m_event_name.isEmpty()){
            const QByteArray name = m_event_name;
            const QByteArray data = m_event_data;
            m_event_name.clear();
            m_event_data.clear();
            m_event_has_data = false;
            handle_event(name, data);
        }
        return;
    }
    if (line.startsWith(':')){
        //  A comment.
        return;
    }
    const qsizetype colon = line.indexOf(':');
    const QByteArray field = colon < 0 ? line : line.left(colon);
    QByteArray value = colon < 0 ? QByteArray() : line.mid(colon + 1);
    if (value.startsWith(' ')){
        value.remove(0, 1);
    }
    if (field == "event"){
        m_event_name = value;
    }else if (field == "data"){
        if (m_event_has_data){
            m_event_data += '\n';
        }
        m_event_data += value;
        m_event_has_data = true;
    }
}

void MessageStream::read_usage(const QJsonObject& usage){
    //  The numbers of a later event replace those of an earlier one: they
    //  are totals, not additions.
    if (usage.value("input_tokens").isDouble()){
        m_usage.input = token_count(usage.value("input_tokens"));
    }
    if (usage.value("cache_creation_input_tokens").isDouble()){
        m_usage.cache_write = token_count(usage.value("cache_creation_input_tokens"));
    }
    if (usage.value("cache_read_input_tokens").isDouble()){
        m_usage.cache_read = token_count(usage.value("cache_read_input_tokens"));
    }
    if (usage.value("output_tokens").isDouble()){
        m_usage.output = token_count(usage.value("output_tokens"));
    }
    //  Only OpenRouter says it. With a key of a maker's own that the user gave
    //  to OpenRouter ("is_byok"), the maker sends a bill as well.
    if (usage.value("cost").isDouble()){
        m_reported_usd = std::max(0.0, usage.value("cost").toDouble());
        if (usage.value("is_byok").toBool()){
            m_reported_usd += std::max(
                0.0, usage.value("cost_details").toObject().value("upstream_inference_cost").toDouble()
            );
        }
    }
}

void MessageStream::close_block(Block& block){
    block.closed = true;
    const QString type = block.object.value("type").toString();
    if (type == "text"){
        block.object["text"] = block.text;
        if (block.has_citations){
            block.object["citations"] = block.citations;
        }
    }else if (type == "thinking"){
        block.object["thinking"] = block.text;
        block.object["signature"] = block.signature;
    }else if (type == "tool_use" || type == "server_tool_use"){
        QJsonObject input;
        bool valid = true;
        if (!block.input_json.trimmed().isEmpty()){
            QJsonParseError error;
            const QJsonDocument document = QJsonDocument::fromJson(block.input_json, &error);
            if (error.error == QJsonParseError::NoError && document.isObject()){
                input = document.object();
            }else{
                valid = false;
            }
        }else if (block.object.value("input").isObject()){
            //  Given whole with the start of the block.
            input = block.object.value("input").toObject();
        }
        block.object["input"] = input;
        if (!valid){
            m_broken_tool_calls.append(block.object.value("id").toString());
        }
    }
}

//  A note is a paragraph of its own.
void MessageStream::tell(const QString& text, bool note){
    if (!on_text || text.isEmpty()){
        return;
    }
    const bool new_paragraph = m_told && (note || m_told_note);
    m_told = true;
    m_told_note = note;
    on_text(new_paragraph ? "\n\n" + text : text);
}

//  Whole, at the end of its block: only then it can be told from the API's own
//  words about an answer that was cut off.
void MessageStream::tell_note(const Block& block){
    if (!notes_in_thinking || block.object.value("type").toString() != "thinking"){
        return;
    }
    const QString note = block.text.trimmed();
    if (note != QLatin1String(CUT_OFF_NOTE)){
        tell(note, true);
    }
}

void MessageStream::handle_event(const QByteArray& name, const QByteArray& data){
    QJsonParseError parse_error;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parse_error);
    if (parse_error.error != QJsonParseError::NoError || !document.isObject()){
        //  Not an event of this API (or a new kind without JSON): passed over.
        return;
    }
    const QJsonObject event = document.object();
    QString type = event.value("type").toString();
    if (type.isEmpty()){
        type = QString::fromUtf8(name);
    }

    if (type == "message_start"){
        m_started = true;
        const QJsonObject message = event.value("message").toObject();
        m_model = message.value("model").toString();
        m_id = message.value("id").toString();
        read_usage(message.value("usage").toObject());
        return;
    }
    if (type == "content_block_start"){
        m_started = true;
        Block& block = block_at(event.value("index").toInt());
        block = Block();
        block.present = true;
        block.object = event.value("content_block").toObject();
        const QString block_type = block.object.value("type").toString();
        if (block_type == "text"){
            block.text = block.object.value("text").toString();
        }else if (block_type == "thinking"){
            block.text = block.object.value("thinking").toString();
            block.signature = block.object.value("signature").toString();
        }else if (block_type == "tool_use"){
            block.object["id"] = clean_call_id(block.object.value("id").toString());
            if (on_tool){
                on_tool(block.object.value("name").toString());
            }
        }
        if (block_type == "text"){
            tell(block.text, false);
        }
        return;
    }
    if (type == "content_block_delta"){
        Block& block = block_at(event.value("index").toInt());
        if (!block.present || block.closed){
            return;
        }
        const QJsonObject delta = event.value("delta").toObject();
        const QString delta_type = delta.value("type").toString();
        if (delta_type == "text_delta"){
            const QString text = delta.value("text").toString();
            block.text += text;
            tell(text, false);
        }else if (delta_type == "input_json_delta"){
            block.input_json += delta.value("partial_json").toString().toUtf8();
        }else if (delta_type == "thinking_delta"){
            block.text += delta.value("thinking").toString();
        }else if (delta_type == "signature_delta"){
            block.signature += delta.value("signature").toString();
        }else if (delta_type == "citations_delta"){
            block.citations.append(delta.value("citation"));
            block.has_citations = true;
        }
        //  Other kinds of delta: a newer API. The block stays as it is.
        return;
    }
    if (type == "content_block_stop"){
        Block& block = block_at(event.value("index").toInt());
        if (block.present && !block.closed){
            close_block(block);
            tell_note(block);
        }
        return;
    }
    if (type == "message_delta"){
        const QJsonObject delta = event.value("delta").toObject();
        if (delta.value("stop_reason").isString()){
            m_stop_reason = delta.value("stop_reason").toString();
        }
        read_usage(event.value("usage").toObject());
        return;
    }
    if (type == "message_stop"){
        m_complete = true;
        return;
    }
    if (type == "error"){
        m_failed = true;
        const QJsonObject error = event.value("error").toObject();
        m_error_type = error.value("type").toString();
        m_error_message = error_message_of(error);
        m_error_status = error.value("code").toInt();
        return;
    }
    //  "ping", and kinds of event a newer API adds: nothing to do.
}

Usage MessageStream::usage_so_far() const{
    Usage usage = m_usage;
    qint64 characters = 0;
    for (const Block& block : m_blocks){
        characters += block.text.size() + block.input_json.size();
    }
    usage.output = std::max(usage.output, characters / 4);
    return usage;
}

QJsonArray MessageStream::content() const{
    QJsonArray content;
    for (const Block& block : m_blocks){
        if (block.present){
            content.append(block.object);
        }
    }
    return content;
}



//  The client.

QString api_error_text(
    const QString& type, int status, const QString& message, const QString& error_code,
    bool workspace_named
){
    if (type == "network"){
        return tr_ui("No answer from the Claude API (%1). Check the internet connection, then try again.").arg(message);
    }
    //  The workspace the request runs in: a key that was not made for one
    //  has to name it. (The API's words, November 2026: "This API key is
    //  not scoped to a workspace, so this request must include the
    //  anthropic-workspace-id header with the ID of the workspace to use.",
    //  and "anthropic-workspace-id header must be a valid workspace ID.")
    if (message.contains("anthropic-workspace-id") || message.contains("scoped to a workspace")){
        if (!workspace_named){
            return tr_ui(
                "This API key was not made for one workspace, so the Claude API has to be told which workspace to "
                "use. Either make a new key in the Claude Console and choose a workspace for it, or enter the "
                "workspace's ID (wrkspc_..., on the Console's page Workspaces) in the settings of this panel. (%1)"
            ).arg(message);
        }
        return tr_ui(
            "The Claude API did not take the workspace ID of this panel's settings. Check it against the "
            "Console's page Workspaces (it starts with wrkspc_). (%1)"
        ).arg(message);
    }
    //  Sent along with each request: what to look at when the API does not
    //  find, or does not allow, what was asked for.
    const QString workspace_hint = workspace_named
        ? " " + tr_ui(
            "The workspace ID of this panel's settings is sent with each request: check it too, or clear it "
            "for a key that was made for one workspace."
        )
        : QString();
    if (type == "authentication_error" || status == 401){
        return tr_ui("The Claude API did not accept the API key. Check the key in the settings of this panel. (%1)").arg(message);
    }
    if (type == "billing_error"){
        return tr_ui("The Claude API reports a problem with the billing of this account: %1").arg(message);
    }
    if (type == "permission_error"){
        return tr_ui("This API key may not use what was asked for: %1").arg(message) + workspace_hint;
    }
    if (type == "rate_limit_error"){
        if (error_code == "enforced_spend_limit_reached"){
            return tr_ui("The spending limit of this API account is reached: %1").arg(message);
        }
        return tr_ui("The Claude API's limit for this account is reached for the moment. Wait a little, then try again. (%1)").arg(message);
    }
    if (type == "overloaded_error" || status == 529){
        return tr_ui("The Claude API is overloaded right now. Try again in a moment.");
    }
    if (type == "not_found_error"){
        return
            tr_ui("The Claude API does not know what was asked for (%1). Pick another model in this panel.").arg(message) +
            workspace_hint;
    }
    if (type == "request_too_large" || status == 413){
        return tr_ui("The conversation has become too large for the Claude API. Start a new one.");
    }
    if (type == "invalid_request_error"){
        return tr_ui("The Claude API refused the request: %1").arg(message);
    }
    if (message.isEmpty()){
        return tr_ui("The Claude API answered with an error (HTTP %1).").arg(QString::number(status));
    }
    return tr_ui("The Claude API reported an error: %1").arg(message);

}

bool on_own_network(const QString& base_url){
    QString host = QUrl(base_url).host().toLower();
    while (host.endsWith('.')){
        host.chop(1);
    }
    if (host.isEmpty()){
        return false;
    }
    //  (An IPv6 address can have the name of a network card after it: "%eth0".)
    const QHostAddress address(host.section('%', 0, 0));
    if (!address.isNull()){
        //  100.64.0.0/10: how a VPN such as Tailscale numbers the user's own
        //  computers.
        //  0.0.0.0 and ::: how Ollama and llama.cpp write "every address of
        //  this computer".
        return
            address == QHostAddress(QHostAddress::AnyIPv4) || address == QHostAddress(QHostAddress::AnyIPv6) ||
            address.isLoopback() || address.isPrivateUse() || address.isLinkLocal() ||
            address.isUniqueLocalUnicast() ||
            address.isInSubnet(QHostAddress("100.64.0.0"), 10);
    }
    if (!host.contains('.')){
        //  "localhost", or a computer's name.
        return true;
    }
    for (const char* tail : {".localhost", ".local", ".lan", ".home", ".internal", ".home.arpa", ".fritz.box", ".ts.net"}){
        if (host.endsWith(QLatin1String(tail))){
            return true;
        }
    }
    return false;
}

bool OtherModel::ready() const{
    switch (service){
    case AiService::CLAUDE:
        return false;
    case AiService::OPENAI:
    case AiService::CHATGPT:
    case AiService::OPENROUTER:
        return !key.isEmpty() && !model.isEmpty();
    case AiService::LOCAL:
        return !base_url.isEmpty() && !model.isEmpty();
    case AiService::NOT_KNOWN:
        return false;
    }
    return false;
}

QString not_ready_text(const OtherModel& model){
    if (model.service == AiService::NOT_KNOWN){
        return tr_ui(
            "The AI that is chosen is one that this version of AIPlaysAll does not know. Choose another one under "
            "Settings, AI services, in the AI Assistant."
        );
    }
    if (model.service == AiService::OPENAI){
        return model.key.isEmpty()
            ? tr_ui(
                "The AI is set to OpenAI, but there is no key of OpenAI yet. Add one under Settings, AI services, in "
                "the AI Assistant."
            )
            : tr_ui(
                "The AI is set to OpenAI, but no model is chosen yet. Choose one under Settings, AI services, in the "
                "AI Assistant."
            );
    }
    if (model.service == AiService::CHATGPT){
        return model.key.isEmpty()
            ? tr_ui(
                "The AI is set to your ChatGPT plan, but you are not signed in with ChatGPT. Sign in under Settings, AI "
                "services, in the AI Assistant."
            )
            : tr_ui(
                "The AI is set to your ChatGPT plan, but no model is chosen yet. Choose one under Settings, AI "
                "services, in the AI Assistant."
            );
    }
    if (model.service != AiService::OPENROUTER){
        return tr_ui(
            "The AI is set to a model on your own computer, but its address or its name is missing. Fill them in "
            "under Settings, AI services, in the AI Assistant."
        );
    }
    return model.key.isEmpty()
        ? tr_ui(
            "The AI is set to OpenRouter, but there is no key of OpenRouter yet. Sign in or add one under "
            "Settings, AI services, in the AI Assistant."
        )
        : tr_ui(
            "The AI is set to OpenRouter, but no model is chosen yet. Choose one under Settings, AI services, in "
            "the AI Assistant."
        );
}

QString no_pictures_text(const OtherModel& model){
    return tr_ui(
        "The model %1 does not see pictures, and what plays has to look at the game. Choose another model under "
        "Settings, AI services, in the AI Assistant."
    ).arg(model.shown_name());
}

QString not_for_viewers_text(){
    return tr_ui(
        "What viewers of the stream start does not go to your ChatGPT plan: OpenAI lets only you use that. Choose "
        "another AI for \"The AI that plays\" under Settings, AI services, in the AI Assistant."
    );
}

double OtherModel::cost(const Usage& used) const{
    if (price() != Price::KNOWN){
        return 0;
    }
    const bool is_long = long_tokens > 0 && used.prompt() > long_tokens;
    return (
        (is_long ? long_input : 1) * (
            (double)used.input * input_usd +
            (double)used.cache_write * (cache_write_usd >= 0 ? cache_write_usd : input_usd) +
            (double)used.cache_read * (cache_read_usd >= 0 ? cache_read_usd : input_usd)
        ) +
        (is_long ? long_output : 1) * (double)used.output * output_usd
    ) / 1000000.0;
}

OtherModel::Price OtherModel::price() const{
    if (input_usd > 0 || output_usd > 0){
        return input_usd >= 0 && output_usd >= 0 ? Price::KNOWN : Price::UNKNOWN;
    }
    if (input_usd == 0 && output_usd == 0){
        return Price::FREE;
    }
    return service == AiService::LOCAL && on_own_network(base_url) ? Price::FREE : Price::UNKNOWN;
}

QString normalize_local_url(const QString& entered){
    QString text = entered.trimmed();
    if (text.isEmpty()){
        return QString();
    }
    if (!text.contains("://")){
        text = (on_own_network("http://" + text) ? "http://" : "https://") + text;
    }
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || (url.scheme() != "http" && url.scheme() != "https")){
        return QString();
    }
    url.setQuery(QString());
    url.setFragment(QString());
    url.setUserInfo(QString());
    QString path = url.path();
    while (path.endsWith('/')){
        path.chop(1);
    }
    //  The address of the API itself, as other programs ask for it.
    for (const char* tail : {"/v1/messages", "/v1/models", "/v1"}){
        if (path.endsWith(QLatin1String(tail))){
            path.chop((qsizetype)strlen(tail));
            break;
        }
    }
    url.setPath(path);
    return url.toString();
}

QString local_error_text(const QString& type, int status, const QString& message, const QString& base_url){
    if (type == "network"){
        return tr_ui(
            "No answer from the local model's server at %1 (%2). Is the server running (Ollama, LM Studio, "
            "llama.cpp...) and is the address right?"
        ).arg(base_url, message);
    }
    const QString lower = message.toLower();
    //  Ollama: "<model> does not support tools"; others say it alike.
    if (lower.contains("support") && lower.contains("tool")){
        return tr_ui(
            "This local model cannot use tools, and AIPlaysAll needs them (to press buttons, to look at the "
            "game, to read the log). Choose a model that supports tools. (%1)"
        ).arg(message);
    }
    if ((lower.contains("support") || lower.contains("vision") || lower.contains("multimodal")) &&
        (lower.contains("image") || lower.contains("vision") || lower.contains("multimodal"))
    ){
        return tr_ui(
            "This local model cannot see pictures, and AI Plays and \"look at the game\" send it pictures of "
            "the game. Choose a model with vision. (%1)"
        ).arg(message);
    }
    if (status == 404 || type == "not_found_error"){
        return tr_ui(
            "The server at %1 does not know this model, or does not speak the Messages API at /v1/messages. "
            "Check the model's name (press \"Test the connection\" for the list), and update the server if it "
            "is old. (%2)"
        ).arg(base_url, message.isEmpty() ? QString("HTTP 404") : message);
    }
    if (status == 401 || status == 403 || type == "authentication_error"){
        return tr_ui("The local model's server did not accept the key. Check it in the settings of this panel. (%1)").arg(message);
    }
    if (lower.contains("context") && (lower.contains("length") || lower.contains("exceed") || lower.contains("size"))){
        return tr_ui(
            "The conversation does not fit in the local model's context. Load the model with a larger context "
            "(32,768 tokens or more), or start a new conversation. (%1)"
        ).arg(message);
    }
    if (message.isEmpty()){
        return tr_ui("The local model's server answered with an error (HTTP %1).").arg(QString::number(status));
    }
    return tr_ui("The local model's server reported an error: %1").arg(message);
}

namespace{

std::vector<HttpHeader> local_headers(const QString& key){
    const QByteArray value = key.isEmpty() ? QByteArray(LOCAL_STAND_IN_KEY) : key.toUtf8();
    return {
        {"x-api-key", value},
        {"authorization", "Bearer " + value},
        {"anthropic-version", API_VERSION_BEFORE},
        {"content-type", "application/json"},
    };
}

//  (Without the headers that name the program to OpenRouter: they are optional,
//  and put it in public lists of who uses what.)
std::vector<HttpHeader> openrouter_headers(const QString& key){
    return {
        {"authorization", "Bearer " + key.toUtf8()},
        {"anthropic-version", API_VERSION_BEFORE},
        {"content-type", "application/json"},
    };
}

std::vector<HttpHeader> api_headers(const QString& key, const QString& workspace, bool old_version){
    std::vector<HttpHeader> headers{
        {"x-api-key", key.toUtf8()},
        {"anthropic-version", old_version ? API_VERSION_BEFORE : API_VERSION},
        {"content-type", "application/json"},
    };
    if (!workspace.isEmpty()){
        headers.push_back(HttpHeader{"anthropic-workspace-id", workspace.toUtf8()});
    }
    return headers;
}

bool is_thinking(const QJsonValue& block){
    const QString type = block.toObject().value("type").toString();
    return type == "thinking" || type == "redacted_thinking";
}
bool has_thinking(const QJsonArray& messages){
    return std::any_of(messages.begin(), messages.end(), [](const QJsonValue& message){
        const QJsonArray content = message.toObject().value("content").toArray();
        return std::any_of(content.begin(), content.end(), is_thinking);
    });
}

//  A picture in the messages from "first" on, also as the result of a tool.
bool has_picture(const QJsonArray& messages, qsizetype first){
    const auto in_blocks = [](const QJsonArray& blocks){
        return std::any_of(blocks.begin(), blocks.end(), [](const QJsonValue& block){
            return block.toObject().value("type").toString() == "image";
        });
    };
    for (qsizetype index = first; index < messages.size(); index++){
        const QJsonArray content = messages.at(index).toObject().value("content").toArray();
        if (in_blocks(content) || std::any_of(content.begin(), content.end(), [&](const QJsonValue& block){
            return in_blocks(block.toObject().value("content").toArray());
        })){
            return true;
        }
    }
    return false;
}

//  With the API of OpenAI, whoever pays.
bool is_at_openai(const OtherModel& other){
    return other.service == AiService::OPENAI || other.service == AiService::CHATGPT;
}

//  About how many tokens something of a request is.
qint64 rough_tokens(const QJsonValue& value){
    //  Of a picture of the game, whatever its bytes are.
    const qint64 PICTURE = 1200;
    if (value.isString()){
        return value.toString().size() / 4;
    }
    qint64 tokens = 0;
    for (const QJsonValue& item : value.toArray()){
        tokens += rough_tokens(item);
    }
    const QJsonObject object = value.toObject();
    if (object.value("type").toString() == "image"){
        return PICTURE;
    }
    for (auto item = object.begin(); item != object.end(); ++item){
        //  (The signature of a thought has the answer in it that is next to it.)
        if (item.key() != QLatin1String("signature")){
            tokens += item.key().size() / 4 + rough_tokens(item.value());
        }
    }
    return tokens;
}

//  The error of an answer that is not a stream: its JSON body.
void read_error_body(const QByteArray& body, QString& type, QString& message, QString& error_code){
    const QJsonDocument document = QJsonDocument::fromJson(body);
    const QJsonObject error = document.object().value("error").toObject();
    type = error.value("type").toString();
    message = error_message_of(error);
    error_code = error.value("details").toObject().value("error_code").toString();
    if (type.isEmpty() && message.isEmpty()){
        //  Not from the API itself (something in between): what it says, cut short.
        message = QString::fromUtf8(body.left(300)).simplified();
    }
}

}


QJsonArray without_thinking(const QJsonArray& messages){
    QJsonArray kept;
    for (const QJsonValue& value : messages){
        QJsonObject message = value.toObject();
        if (message.value("role").toString() == "assistant" && message.value("content").isArray()){
            QJsonArray content;
            for (const QJsonValue& block : message.value("content").toArray()){
                if (!is_thinking(block)){
                    content.append(block);
                }
            }
            if (content.isEmpty()){
                content.append(QJsonObject{{"type", "text"}, {"text", "(No text.)"}});
            }
            message["content"] = content;
        }
        kept.append(message);
    }
    return kept;
}


class ClaudeClient::Operation
    : public HttpCall
    , public std::enable_shared_from_this<ClaudeClient::Operation>
{
public:
    Operation(
        ClaudeClient& client,
        const ClaudeRequest& request,
        ClaudeEvents events,
        std::function<void(const ClaudeReply& reply)> done
    )
        : m_client(client)
        , m_alive(client.m_alive)
        , m_request(request)
        , m_events(std::move(events))
        , m_done(std::move(done))
        , m_other(m_request.ask ? *m_request.ask : client.other_model(m_request.use))
    {}

    void start(){
        //  Stays until it is done or aborted, whoever keeps the handle.
        m_self = shared_from_this();
        //  Not from inside send().
        QTimer::singleShot(0, &m_context, [this]{
            attempt();
        });
    }

    virtual void abort() override{
        if (m_finished){
            return;
        }
        m_finished = true;
        if (m_call){
            m_call->abort();
            m_call.reset();
            //  What came in is paid for, also when nobody waits for the rest.
            if (*m_alive && m_stream){
                count_try(m_openai ? broken_off_usage() : m_stream->usage_so_far());
            }
        }
        if (m_events.broken_off){
            m_events.broken_off(m_usage);
        }
        release();
    }

private:
    //  Lets go of itself, once nothing of it runs any more. (Not from one
    //  of its own timers' handlers: the timers go with it.)
    void release(){
        std::shared_ptr<Operation> self = std::move(m_self);
        m_self.reset();
        if (self){
            QTimer::singleShot(0, [self]{});
        }
    }

    void finish(ClaudeReply reply){
        if (m_finished){
            return;
        }
        m_finished = true;
        m_call.reset();
        if (m_events.status){
            m_events.status(QString());
        }
        reply.usage = m_usage;
        std::function<void(const ClaudeReply& reply)> done = std::move(m_done);
        release();
        if (done){
            done(reply);
        }
    }

    void fail(int status, const QString& type, const QString& message, const QString& error_code){
        ClaudeReply reply;
        reply.ok = false;
        reply.status = status;
        reply.error_type = type;
        switch (m_other.service){
        case AiService::CLAUDE:
            reply.error_message = api_error_text(type, status, message, error_code, m_workspace_named);
            break;
        case AiService::OPENAI:
            reply.error_message = openai_error_text(type, message, error_code);
            break;
        case AiService::CHATGPT:
            reply.error_message = chatgpt_error_text(type, message, error_code);
            break;
        case AiService::OPENROUTER:
            reply.error_message = openrouter_error_text(type, status, message);
            break;
        case AiService::LOCAL:
            reply.error_message = local_error_text(type, status, message, m_other.base_url);
            break;
        case AiService::NOT_KNOWN:
            reply.error_message = not_ready_text(m_other);
            break;
        }
        finish(std::move(reply));
    }

    //  Ends without having asked anything.
    void refuse(const char* type, const QString& message){
        ClaudeReply reply;
        reply.error_type = type;
        reply.error_message = message;
        finish(std::move(reply));
    }

    void attempt(){
        if (m_finished || !*m_alive){
            return;
        }
        if (m_other.active() ? !m_other.ready() : m_client.current_key().isEmpty()){
            //  (Never to Claude instead of the AI that the user chose.)
            refuse("no_key", m_other.active()
                ? not_ready_text(m_other)
                : tr_ui("There is no API key yet. Add one in the settings of this panel.")
            );
            return;
        }
        if (!serves(m_other.service, m_request.use)){
            refuse("not_for_viewers", not_for_viewers_text());
            return;
        }
        if (m_request.use != AiUse::CHAT && !m_other.pictures && has_picture(m_request.messages, 0)){
            //  (Chosen while something plays: it would go on blind, and that
            //  costs money too.)
            refuse("no_pictures", no_pictures_text(m_other));
            return;
        }
        if (m_client.m_spend_check && !free_of_charge()){
            const QString refusal = m_client.m_spend_check();
            if (!refusal.isEmpty()){
                refuse("budget", refusal);
                return;
            }
        }
        if (m_other.service != AiService::CHATGPT || !m_client.m_tokens){
            ask();
            return;
        }
        const std::shared_ptr<Operation> self = shared_from_this();
        m_client.m_tokens(m_refused_token, [self](const QString& token, const QString& error, bool busy){
            if (self->m_finished || !*self->m_alive){
                return;
            }
            if (!token.isEmpty()){
                self->m_other.key = token;
                self->ask();
                return;
            }
            self->m_try++;
            if (!busy || self->m_try >= MAX_TRIES){
                self->refuse(busy ? "network" : "no_key", error);
                return;
            }
            self->try_again("OpenAI did not renew the sign-in.", self->usual_wait_ms());
        });
    }

    int usual_wait_ms() const{
        return RETRY_WAIT_MS[std::min(m_try, (int)std::size(RETRY_WAIT_MS)) - 1];
    }

    void try_again(const QString& why, int wait_ms){
        wait_ms = (int)((double)wait_ms * m_client.m_retry_scale);
        if (m_events.status){
            m_events.status(
                why + " Trying again in " + QString::number((wait_ms + 999) / 1000) + " s (try " +
                QString::number(m_try + 1) + " of " + QString::number(MAX_TRIES) + ")."
            );
        }
        QTimer::singleShot(wait_ms, &m_context, [this]{
            if (m_events.status){
                m_events.status(QString());
            }
            attempt();
        });
    }

    //  The request itself.
    void ask(){
        m_try++;
        m_stream = std::make_unique<MessageStream>();
        m_stream->on_text = [this](const QString& text){
            if (m_events.text){
                m_events.text(text);
            }
        };
        m_stream->on_tool = [this](const QString& name){
            if (m_events.tool){
                m_events.tool(name);
            }
        };

        m_openai = is_at_openai(m_other) ? std::make_unique<OpenAiStream>(*m_stream) : nullptr;

        HttpRequest request;
        request.method = "POST";
        request.url = QUrl(
            m_openai ? m_other.base_url + OPENAI_RESPONSES_PATH :
            m_other.active() ? m_other.base_url + MESSAGES_PATH : QString::fromLatin1(API_MESSAGES)
        );
        request.headers = m_client.request_headers(m_request, m_other);
        //  The API and OpenRouter send something every few seconds while they
        //  work.
        //  (OpenAI says nothing while its model thinks.)
        request.idle_timeout_ms =
            m_other.service == AiService::LOCAL ? LOCAL_IDLE_TIMEOUT_MS :
            m_openai ? OPENAI_IDLE_TIMEOUT_MS : 180000;
        m_workspace_named = !m_other.active() && !m_client.current_workspace().isEmpty();
        m_stream->notes_in_thinking = m_client.asks_for_notes(m_request, m_other);
        request.body = m_client.request_body(m_request, m_other);
        m_thread_use = m_client.thread_use(m_request, m_other);
        if (m_thread_use == ThreadUse::CREATE){
            m_request.thread->forget();
            m_request.thread->m_fixed = m_client.thread_fixed(m_request, m_other);
        }
        m_usage.sent += request.body.size();

        std::shared_ptr<Operation> self = shared_from_this();
        m_call = m_client.m_transport.send(
            request,
            [self](const QByteArray& piece){
                if (self->m_finished || !*self->m_alive){
                    return;
                }
                if (self->m_openai){
                    self->m_openai->feed(piece);
                }else{
                    self->m_stream->feed(piece);
                }
            },
            [self](const HttpResponse& response){
                if (self->m_finished){
                    return;
                }
                if (!*self->m_alive){
                    self->m_finished = true;
                    self->release();
                    return;
                }
                self->on_response(response);
            }
        );
    }

    void on_response(const HttpResponse& response){
        m_call.reset();
        if (m_openai){
            m_openai->finish();
        }
        m_stream->finish();

        //  What this try used, also when it failed halfway.
        count_try(m_openai && !m_openai->ended() ? broken_off_usage() : m_stream->usage());

        if (response.ok() && m_stream->complete() && !m_stream->failed()){
            keep_thread();
            ClaudeReply reply;
            reply.ok = true;
            reply.status = response.status;
            reply.stop_reason = m_stream->stop_reason();
            reply.content = m_stream->content();
            reply.broken_tool_calls = m_stream->broken_tool_calls();
            reply.model = m_stream->model();
            finish(std::move(reply));
            return;
        }

        //  What went wrong.
        int status = response.status;
        QString type;
        QString message;
        QString error_code;
        if (m_stream->failed()){
            type = m_stream->error_type();
            message = m_stream->error_message();
            if (m_stream->error_status() > 0){
                status = m_stream->error_status();
            }
            if (m_openai){
                error_code = m_openai->error().code;
            }
        }else if (status != 0 && (status < 200 || status >= 300)){
            if (m_openai){
                const OpenAiError error = read_openai_error(status, response.body);
                status = error.status;
                type = error.type;
                message = error.message;
                error_code = error.code;
            }else{
                read_error_body(response.body, type, message, error_code);
            }
        }else if (!response.error.isEmpty()){
            type = "network";
            message = response.error;
        }else{
            type = "network";
            message = "the answer ended before it was complete";
        }

        //  The sign-in with ChatGPT gave a token that does not work any more: once
        //  more with another one. (Not counted as a try.)
        if (status == 401 && m_other.service == AiService::CHATGPT && m_client.m_tokens && m_refused_token.isEmpty()){
            m_refused_token = m_other.key;
            m_try--;
            attempt();
            return;
        }

        //  The API cannot go on with the conversation it kept, or does not
        //  keep it: once more with all of it. (Not counted as a try: it says so
        //  before Claude reads anything, so it costs nothing.)
        if (thread_refused(status, error_code, message)){
            m_try--;
            attempt();
            return;
        }

        //  Something this API does not take: once more without it, and
        //  without it from now on. (Not counted as a try. Not for what it
        //  says about the workspace: that is for the user to set right. Not for
        //  a local model: none of it is sent there.)
        if (status == 400 && m_other.service != AiService::LOCAL && !message.contains("anthropic-workspace-id")){
            bool again = false;
            Refused& refused = m_client.m_refused[refused_by(m_other)];
            if (!refused.auto_cache && message.contains("cache_control")){
                refused.auto_cache = true;
                again = true;
            }else if (
                !refused.effort && !m_request.effort.isEmpty() &&
                (message.contains("output_config") || message.contains("effort"))
            ){
                refused.effort = true;
                again = true;
            }else if (m_other.active()){
                //  What it thought cannot go back to it: a model moved to
                //  another of its makers, for one.
                if (!refused.thinking && has_thinking(m_request.messages) && (
                    message.contains("thinking") || message.contains("reasoning") ||
                    message.contains("signature") || message.contains("encrypted")
                )){
                    refused.thinking = true;
                    again = true;
                }
            }else if (
                m_stream->notes_in_thinking &&
                (message.contains("display") || message.contains("anthropic-beta"))
            ){
                refused.notes = true;
                again = true;
            }else if (!refused.version && message.contains("anthropic-version")){
                refused.version = true;
                again = true;
            }
            if (again){
                m_try--;
                attempt();
                return;
            }
        }

        bool retry = false;
        int wait_ms = usual_wait_ms();
        QString why;
        if (
            type == "network" || type == "overloaded_error" || type == "api_error" || type == "timeout_error" ||
            status == 408 || status == 500 || status == 502 || status == 503 || status == 504 || status == 529
        ){
            retry = true;
            const bool broke_off = type == "network";
            switch (m_other.service){
            case AiService::CLAUDE:
                why = broke_off ? "The connection to the Claude API broke off." : "The Claude API is busy.";
                break;
            case AiService::OPENAI:
            case AiService::CHATGPT:
                why = broke_off ? "The connection to OpenAI broke off." : "OpenAI is busy.";
                break;
            case AiService::OPENROUTER:
                why = broke_off ? "The connection to OpenRouter broke off." : "The AI at OpenRouter is busy.";
                break;
            case AiService::LOCAL:
                why = broke_off ? "The connection to the local model broke off." : "The local model is busy.";
                break;
            case AiService::NOT_KNOWN:
                break;
            }
        }else if (type == "rate_limit_error" || status == 429){
            //  (OpenRouter's limit for its free models counts per day.)
            if (error_code != "enforced_spend_limit_reached" && !message.contains("per-day")){
                retry = true;
                switch (m_other.service){
                case AiService::CLAUDE:
                    why = "The Claude API asks to slow down.";
                    break;
                case AiService::OPENAI:
                case AiService::CHATGPT:
                    why = "OpenAI asks to slow down.";
                    break;
                case AiService::OPENROUTER:
                    why = "OpenRouter asks to slow down.";
                    break;
                case AiService::LOCAL:
                    why = "The local model asks to slow down.";
                    break;
                case AiService::NOT_KNOWN:
                    break;
                }
                bool has_wait = false;
                const double seconds = response.header("retry-after").toDouble(&has_wait);
                if (has_wait && seconds >= 0){
                    wait_ms = (int)(std::min(seconds, 3600.0) * 1000.0) + 500;
                }
                if (wait_ms > LONGEST_WAIT_MS){
                    retry = false;
                }
            }
        }

        if (!retry || m_try >= MAX_TRIES){
            fail(status, type, message, error_code);
            return;
        }

        if (m_stream->started() && m_events.restart){
            m_events.restart();
        }
        try_again(why, wait_ms);
    }

    //  A model on the user's own network, or one whose price is 0.
    bool free_of_charge() const{
        return m_other.active() && m_other.price() == OtherModel::Price::FREE && !m_client.refused(m_other).charged;
    }

    //  Of an answer that OpenAI did not end itself: only its end would have said
    //  what it used, and it is billed all the same. About what was sent, and what
    //  came in of the answer.
    Usage broken_off_usage() const{
        Usage used = m_stream->usage_so_far();
        if (used.prompt() == 0){
            used.input = rough_tokens(m_request.system) + rough_tokens(m_request.tools) + rough_tokens(m_request.messages);
        }
        return used;
    }

    //  Counts what the last try used.
    void count_try(Usage used){
        if (!m_stream->started()){
            return;
        }
        used.requests = 1;
        const double reported = m_other.service == AiService::OPENROUTER ? m_stream->reported_usd() : -1;
        if (reported >= 0){
            used.cost_usd = reported;
            if (reported > 0 && free_of_charge()){
                m_client.m_refused[ClaudeClient::refused_by(m_other)].charged = true;
            }
        }else if (m_other.active()){
            used.cost_known = m_other.price() != OtherModel::Price::UNKNOWN;
            used.cost_usd = m_other.cost(used);
        }else{
            const QString model = m_stream->model().isEmpty() ? m_request.model : m_stream->model();
            used.cost_known = estimate_cost(
                model, used.input, used.cache_write, used.cache_read, used.output, used.cost_usd
            );
        }
        m_usage.add(used);
        if (m_client.m_spend_record && !free_of_charge()){
            m_client.m_spend_record(used);
        }
    }

    //  The API has the conversation now, up to the answer that just came.
    void keep_thread(){
        if (m_thread_use == ThreadUse::NONE){
            return;
        }
        MessageThread& thread = *m_request.thread;
        thread.m_replayed = m_replay;
        thread.m_pictures = has_picture(m_request.messages, 0);
        thread.m_messages = m_request.messages.size() + 1;
        //  After a refusal the API wants a new thread, without what led to it.
        thread.m_answer = m_stream->stop_reason() == "refusal" ? QString() : m_stream->id();
    }

    //  Whether an error is about the thread: then the next try sends the whole
    //  conversation.
    bool thread_refused(int status, const QString& error_code, const QString& message){
        if (m_thread_use == ThreadUse::NONE || (status != 400 && status != 404 && status != 413)){
            return false;
        }
        MessageThread& thread = *m_request.thread;
        const bool lost =
            error_code == "thread_not_found" || error_code == "thread_already_continued" ||
            error_code == "thread_continue_in_flight" || error_code == "thread_fingerprint_mismatch";
        if (m_thread_use == ThreadUse::CONTINUE && lost){
            //  It kept the conversation too short, or an answer was lost on its
            //  way here. The same right after it got everything once more: it
            //  cannot keep this one.
            thread.m_off = thread.m_replayed;
            m_replay = true;
        }else if (lost || error_code.startsWith("thread_") || message.contains("thread")){
            thread.m_off = true;
        }else if (
            message.contains("cache_control") || message.contains("output_config") || message.contains("effort") ||
            message.contains("display") || message.contains("anthropic-")
        ){
            //  About something else that on_response() knows.
            return false;
        }else{
            //  Perhaps the thread, perhaps the conversation itself: without a
            //  thread the API says so once more.
            thread.m_off = true;
        }
        thread.forget();
        return true;
    }

private:
    ClaudeClient& m_client;
    std::shared_ptr<bool> m_alive;
    ClaudeRequest m_request;
    ClaudeEvents m_events;
    std::function<void(const ClaudeReply& reply)> m_done;

    //  The context of the timers: they stop when this is gone.
    QObject m_context;
    std::shared_ptr<HttpCall> m_call;
    std::unique_ptr<MessageStream> m_stream;
    //  In front of it, when OpenAI answers. (After it: it goes first.)
    std::unique_ptr<OpenAiStream> m_openai;
    std::shared_ptr<Operation> m_self;
    Usage m_usage;
    int m_try = 0;
    bool m_finished = false;
    //  The last try named a workspace.
    bool m_workspace_named = false;
    //  The other model that answers (not active: Claude). The same for all
    //  tries, but for the token of ChatGPT: the conversation was made ready for
    //  it.
    OtherModel m_other;
    //  A token of ChatGPT that OpenAI did not take.
    QString m_refused_token;
    //  What the last try did with the conversation's thread.
    ThreadUse m_thread_use = ThreadUse::NONE;
    //  The API had lost the conversation: this request sends all of it again.
    bool m_replay = false;
};



ClaudeClient::ClaudeClient(HttpTransport& transport, KeySource key, KeySource workspace)
    : m_transport(transport)
    , m_key(std::move(key))
    , m_workspace(std::move(workspace))
    , m_alive(std::make_shared<bool>(true))
{}

ClaudeClient::~ClaudeClient(){
    *m_alive = false;
}

QString ClaudeClient::current_key() const{
    return m_key ? m_key().trimmed() : QString();
}
QString ClaudeClient::current_workspace() const{
    return m_workspace ? m_workspace().trimmed() : QString();
}

OtherModel ClaudeClient::other_model(AiUse use) const{
    if (!m_other){
        return OtherModel();
    }
    OtherModel other = m_other(use);
    if (!other.active()){
        return OtherModel();
    }
    other.base_url = normalize_local_url(other.base_url);
    other.model = other.model.trimmed();
    other.key = other.key.trimmed();
    return other;
}

QString ClaudeClient::answers(const QString& model, AiUse use) const{
    return answers(model, other_model(use));
}

QString ClaudeClient::refused_by(const OtherModel& other){
    if (!other.active()){
        return QString();
    }
    //  (The same address and the same model, for two accounts.)
    return (other.service == AiService::CHATGPT ? "ChatGPT " : "") + other.base_url + " " + other.model;
}

ClaudeClient::Refused ClaudeClient::refused(const OtherModel& other) const{
    const auto found = m_refused.find(refused_by(other));
    return found == m_refused.end() ? Refused() : found->second;
}

std::vector<HttpHeader> ClaudeClient::request_headers() const{
    return api_headers(current_key(), current_workspace(), refused(OtherModel()).version);
}

std::vector<HttpHeader> ClaudeClient::request_headers(const ClaudeRequest& request, const OtherModel& other) const{
    switch (other.service){
    case AiService::CLAUDE:
        break;
    case AiService::OPENAI:
    case AiService::CHATGPT:
        return openai_headers(other.key);
    case AiService::OPENROUTER:
        return openrouter_headers(other.key);
    case AiService::LOCAL:
        return local_headers(other.key);
    case AiService::NOT_KNOWN:
        return {};
    }
    std::vector<HttpHeader> headers = request_headers();
    QByteArrayList betas;
    if (asks_for_notes(request, other)){
        betas << NOTES_BETA;
    }
    if (thread_use(request, other) != ThreadUse::NONE){
        betas << THREADS_BETA;
    }
    if (!betas.isEmpty()){
        headers.push_back(HttpHeader{"anthropic-beta", betas.join(',')});
    }
    return headers;
}

ClaudeClient::ThreadUse ClaudeClient::thread_use(const ClaudeRequest& request, const OtherModel& other) const{
    if (!request.thread || request.thread->m_off || other.active()){
        return ThreadUse::NONE;
    }
    const MessageThread& thread = *request.thread;
    if (!thread.active() || thread.m_messages > request.messages.size() || thread.m_fixed != thread_fixed(request, other)){
        return ThreadUse::CREATE;
    }
    //  A thread without pictures does not take its first one later.
    return thread.m_pictures || !has_picture(request.messages, thread.m_messages) ? ThreadUse::CONTINUE : ThreadUse::CREATE;
}

QByteArray ClaudeClient::thread_fixed(const ClaudeRequest& request, const OtherModel& other) const{
    QJsonObject frame = request_frame(request, other);
    frame.remove("max_tokens");
    return QCryptographicHash::hash(QJsonDocument(frame).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256);
}

bool ClaudeClient::asks_for_notes(const ClaudeRequest& request, const OtherModel& other) const{
    if (refused(other).notes || other.active() || request.tools.isEmpty()){
        return false;
    }
    return std::any_of(
        std::begin(Models::NOTES_IN_THINKING), std::end(Models::NOTES_IN_THINKING),
        [&](const char* id){ return request.model.startsWith(QLatin1String(id)); }
    );
}

QByteArray ClaudeClient::request_body(const ClaudeRequest& request) const{
    return request_body(request, request.ask ? *request.ask : other_model(request.use));
}

QByteArray ClaudeClient::request_body(const ClaudeRequest& request, const OtherModel& other) const{
    QJsonObject body = request_frame(request, other);
    QJsonArray messages = request.messages;
    switch (thread_use(request, other)){
    case ThreadUse::NONE:
        break;
    case ThreadUse::CREATE:
        body["thread"] = QJsonObject{{"type", "create"}};
        break;
    case ThreadUse::CONTINUE:
        //  The API has the instructions and the tools too, and takes them only
        //  once.
        body.remove("system");
        body.remove("tools");
        body["thread"] = QJsonObject{
            {"type", "continue"}, {"previous_message_id", request.thread->m_answer},
        };
        messages = QJsonArray();
        for (qsizetype index = request.thread->m_messages; index < request.messages.size(); index++){
            messages.append(request.messages.at(index));
        }
        break;
    }
    if (refused(other).thinking){
        messages = without_thinking(messages);
    }
    if (other.active() && !other.pictures){
        //  (Of the AI before this one, or of a tool.)
        messages = without_pictures(messages);
    }else if (
        other.active() && !is_at_openai(other) &&
        !(other.service == AiService::OPENROUTER && is_claude_at_openrouter(other.model))
    ){
        messages = pictures_after_results(messages);
    }
    body["messages"] = messages;
    if (is_at_openai(other)){
        body = other.service == AiService::CHATGPT ? chatgpt_request(body) : openai_request(body);
    }
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QJsonObject ClaudeClient::request_frame(const ClaudeRequest& request, const OtherModel& other) const{
    const Refused without = refused(other);
    QJsonObject body;
    body["model"] = other.active() ? other.model : request.model;
    //  (What a model at OpenAI or OpenRouter thinks counts as well, and not every
    //  one can be told to think less: with a few hundred tokens nothing is left
    //  for the answer.)
    int max_tokens = request.max_tokens;
    if (is_at_openai(other) || other.service == AiService::OPENROUTER){
        max_tokens = std::max(max_tokens, LEAST_TOKENS_THINKING);
    }
    if (other.context > 0){
        //  What it is asked and what it answers have to fit in there together.
        max_tokens = std::min(max_tokens, std::max(other.context / 4, 1024));
    }
    body["max_tokens"] = other.max_output > 0 ? std::min(max_tokens, other.max_output) : max_tokens;
    body["stream"] = true;
    //  A local server does not cache, and not every one takes the effort:
    //  neither is sent there. At OpenRouter only Claude's models are told to
    //  cache: the others do it by themselves.
    if (!without.auto_cache && (
        !other.active() || (other.service == AiService::OPENROUTER && is_claude_at_openrouter(other.model))
    )){
        //  The API marks the end of what can be cached by itself, and moves
        //  the mark along as the conversation grows.
        body["cache_control"] = QJsonObject{{"type", "ephemeral"}};
    }
    if (!request.system.isEmpty()){
        body["system"] = request.system;
    }
    if (!request.tools.isEmpty()){
        body["tools"] = request.tools;
    }
    if (!request.effort.isEmpty() && !without.effort && (
        !other.active() ||
        ((is_at_openai(other) || other.service == AiService::OPENROUTER) && other.effort)
    )){
        body["output_config"] = QJsonObject{{"effort", request.effort}};
    }
    if (asks_for_notes(request, other)){
        //  These models think by themselves ("adaptive"): only what comes back
        //  of it changes.
        body["thinking"] = QJsonObject{{"type", "adaptive"}, {"display", "updates"}};
    }
    return body;
}

std::shared_ptr<HttpCall> ClaudeClient::send(
    const ClaudeRequest& request,
    ClaudeEvents events,
    std::function<void(const ClaudeReply& reply)> done
){
    std::shared_ptr<Operation> operation = std::make_shared<Operation>(
        *this, request, std::move(events), std::move(done)
    );
    operation->start();
    return operation;
}

std::shared_ptr<HttpCall> ClaudeClient::list_models(
    const OtherModel& local,
    std::function<void(const std::vector<ModelChoice>& models, const QString& error)> done
){
    HttpRequest request;
    request.url = local.active()
        ? QUrl(local.base_url + LOCAL_MODELS_PATH)
        : QUrl(QString::fromLatin1(API_MODELS));
    request.headers = local.active() ? local_headers(local.key) : request_headers();
    request.idle_timeout_ms = local.active() ? 10000 : 30000;
    const bool workspace_named = !current_workspace().isEmpty();
    std::shared_ptr<bool> alive = m_alive;
    return m_transport.send(
        request, nullptr,
        [alive, done, workspace_named, local](const HttpResponse& response){
            if (!*alive || !done){
                return;
            }
            if (!response.ok()){
                QString type;
                QString message;
                QString error_code;
                if (response.status == 0){
                    type = "network";
                    message = response.error;
                }else{
                    read_error_body(response.body, type, message, error_code);
                }
                done(
                    std::vector<ModelChoice>(),
                    local.active()
                        ? local_error_text(type, response.status, message, local.base_url)
                        : api_error_text(type, response.status, message, error_code, workspace_named)
                );
                return;
            }
            struct Entry{
                ModelChoice model;
                QString created;
                int rank;
            };
            std::vector<Entry> entries;
            const QJsonArray data = QJsonDocument::fromJson(response.body).object().value("data").toArray();
            for (const QJsonValue& value : data){
                const QJsonObject object = value.toObject();
                const QString lifecycle = object.value("lifecycle").toString();
                if (!lifecycle.isEmpty() && lifecycle != "active"){
                    continue;
                }
                Entry entry;
                entry.model.id = object.value("id").toString();
                entry.model.name = object.value("display_name").toString();
                entry.model.line = object.value("line").toString();
                entry.created = object.value("created_at").toString();
                if (entry.model.id.isEmpty()){
                    continue;
                }
                if (entry.model.name.isEmpty()){
                    entry.model.name = entry.model.id;
                }
                //  The order of the list: by what they are good for here.
                static const char* const LINES[] = {"sonnet", "opus", "haiku", "fable", "mythos"};
                entry.rank = (int)std::size(LINES);
                for (int index = 0; index < (int)std::size(LINES); index++){
                    if (entry.model.line == LINES[index]){
                        entry.rank = index;
                        break;
                    }
                }
                entries.push_back(std::move(entry));
            }
            std::stable_sort(
                entries.begin(), entries.end(),
                [](const Entry& a, const Entry& b){
                    if (a.rank != b.rank){
                        return a.rank < b.rank;
                    }
                    return a.created > b.created;
                }
            );
            std::vector<ModelChoice> models;
            for (Entry& entry : entries){
                models.push_back(std::move(entry.model));
            }
            done(models, QString());
        }
    );
}



}
}
}

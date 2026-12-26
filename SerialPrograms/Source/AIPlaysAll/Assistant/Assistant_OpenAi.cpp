/*  AIPlaysAll Assistant: OpenAI
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <iterator>
#include <initializer_list>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_OpenAi.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

//  The models, the cheapest first
//  (https://developers.openai.com/api/docs/pricing.md): US dollars for a million
//  tokens. What is kept for the next request costs 1.25 times what is read, and
//  a request that sends more than 272,000 tokens costs twice as much for what it
//  sends and 1.5 times as much for what it writes.
struct Spec{
    const char* line;
    const char* id;
    const char* name;
    double input;
    double cache_read;
    double output;
};
const Spec SPECS[] = {
    {"luna",  "gpt-6-luna",    "GPT-6 Luna",    0.10, 0.01, 0.50},
    {"terra", "gpt-6.1-terra", "GPT-6.1 Terra", 1.00, 0.05, 5.00},
    {"sol",   "gpt-6.2-sol",   "GPT-6.2 Sol",   2.00, 0.10, 10.00},
    {"astra", "gpt-6.3-astra", "GPT-6.3 Astra", 8.00, 0.40, 40.00},
};

//  Older ones, of which the price is known: a key can have them too, and most
//  cost more than the ones above.
const Spec OLDER[] = {
    {"", "gpt-5.4-nano",  "GPT-5.4 Nano",  0.20,  0.02,  1.25},
    {"", "gpt-5.6-luna",  "GPT-5.6 Luna",  0.20,  0.02,  1.20},
    {"", "gpt-5.4-mini",  "GPT-5.4 Mini",  0.75,  0.075, 4.50},
    {"", "gpt-5.2",       "GPT-5.2",       1.75,  0.175, 14.00},
    {"", "gpt-6-sol",     "GPT-6 Sol",     2.00,  0.20,  10.00},
    {"", "gpt-6.1-sol",   "GPT-6.1 Sol",   2.00,  0.10,  10.00},
    {"", "gpt-5.6-terra", "GPT-5.6 Terra", 2.00,  0.20,  12.00},
    {"", "gpt-5.4",       "GPT-5.4",       2.50,  0.25,  15.00},
    {"", "gpt-5.5",       "GPT-5.5",       5.00,  0.50,  30.00},
    {"", "gpt-5.6",       "GPT-5.6",       5.00,  0.50,  30.00},
    {"", "gpt-5.6-sol",   "GPT-5.6 Sol",   5.00,  0.50,  30.00},
    {"", "gpt-6.2-astra", "GPT-6.2 Astra", 8.00,  0.40,  40.00},
    {"", "gpt-6-astra",   "GPT-6 Astra",   10.00, 1.00,  50.00},
    {"", "gpt-5.2-pro",   "GPT-5.2 Pro",   21.00, 21.00, 168.00},
    {"", "gpt-5.4-pro",   "GPT-5.4 Pro",   30.00, 30.00, 180.00},
    //  (The most expensive one: see openai_model().)
    {"", "gpt-5.5-pro",   "GPT-5.5 Pro",   30.00, 30.00, 180.00},
};

const Spec* spec_of(const QString& id){
    for (const Spec& spec : SPECS){
        if (id == QLatin1String(spec.id)){
            return &spec;
        }
    }
    for (const Spec& spec : OLDER){
        if (id == QLatin1String(spec.id)){
            return &spec;
        }
    }
    return nullptr;
}

ModelFacts facts_of(const Spec& spec){
    ModelFacts facts;
    facts.input_usd = spec.input;
    facts.output_usd = spec.output;
    facts.cache_read_usd = spec.cache_read;
    facts.cache_write_usd = spec.input * 1.25;
    facts.context = 1050000;
    facts.pictures = true;
    facts.effort = true;
    facts.long_tokens = 272000;
    facts.long_input = 2;
    facts.long_output = 1.5;
    return facts;
}

//  "gpt-6.3-astra": its line and its version. False: another kind of name.
bool read_name(const QString& id, QString& line, double& version){
    static const QRegularExpression NAME("^gpt-(\\d+(?:\\.\\d+)?)-([a-z]+)$");
    const QRegularExpressionMatch match = NAME.match(id);
    if (!match.hasMatch()){
        return false;
    }
    version = match.captured(1).toDouble();
    line = match.captured(2);
    return true;
}

//  The signature of the thinking block that an answer of OpenAI gets: a JSON
//  object with this one key, and all of the answer in it.
const char* const ANSWER_KEY = "openai";

QString compact(const QJsonObject& object){
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

bool is_object(const QString& json){
    return QJsonDocument::fromJson(json.toUtf8()).isObject();
}

QString type_of(const QJsonObject& object){
    return object.value("type").toString();
}

//  A text or a picture for the model. Empty: something else.
QJsonObject input_part(const QJsonObject& block){
    if (type_of(block) == "text"){
        const QString text = block.value("text").toString();
        return text.isEmpty() ? QJsonObject() : QJsonObject{{"type", "input_text"}, {"text", text}};
    }
    if (type_of(block) == "image"){
        const QJsonObject source = block.value("source").toObject();
        const QString url = type_of(source) == "url"
            ? source.value("url").toString()
            : "data:" + source.value("media_type").toString("image/png") + ";base64," + source.value("data").toString();
        return QJsonObject{{"type", "input_image"}, {"image_url", url}, {"detail", "auto"}};
    }
    return QJsonObject();
}

QJsonObject result_item(const QJsonObject& block){
    //  (OpenAI has no field for a tool that failed: the words say it.)
    const QString error = block.value("is_error").toBool() ? "Error: " : "";
    QJsonObject item{
        {"type", "function_call_output"},
        {"call_id", block.value("tool_use_id").toString()},
    };
    const QJsonValue content = block.value("content");
    if (!content.isArray()){
        item["output"] = error + content.toString();
        return item;
    }
    QJsonArray parts;
    QStringList texts;
    bool only_text = true;
    for (const QJsonValue& value : content.toArray()){
        const QJsonObject part = input_part(value.toObject());
        if (part.isEmpty()){
            continue;
        }
        parts.append(part);
        texts.append(part.value("text").toString());
        only_text = only_text && type_of(part) == "input_text";
    }
    if (only_text){
        item["output"] = error + texts.join("\n");
        return item;
    }
    if (!error.isEmpty()){
        parts.prepend(QJsonObject{{"type", "input_text"}, {"text", error.trimmed()}});
    }
    item["output"] = parts;
    return item;
}

//  An answer of OpenAI, as OpenAI wrote it. Empty: the answer is of another AI,
//  or it is not whole any more.
QJsonArray own_answer(const QJsonArray& content){
    QJsonArray items;
    QStringList calls;
    for (const QJsonValue& value : content){
        const QJsonObject block = value.toObject();
        if (type_of(block) == "thinking"){
            const QJsonObject kept = QJsonDocument::fromJson(block.value("signature").toString().toUtf8()).object();
            items = kept.value(QLatin1String(ANSWER_KEY)).toArray();
        }else if (type_of(block) == "tool_use"){
            calls.append(block.value("id").toString());
        }
    }
    QStringList own_calls;
    for (const QJsonValue& value : items){
        const QJsonObject item = value.toObject();
        if (type_of(item) == "function_call"){
            own_calls.append(item.value("call_id").toString());
        }
    }
    //  Each result needs its call.
    return own_calls == calls ? items : QJsonArray();
}

void add_answer(QJsonArray& input, const QJsonArray& content){
    const QJsonArray items = own_answer(content);
    for (const QJsonValue& item : items){
        input.append(item);
    }
    if (!items.isEmpty()){
        return;
    }
    for (const QJsonValue& value : content){
        const QJsonObject block = value.toObject();
        if (type_of(block) == "text"){
            const QString text = block.value("text").toString();
            if (!text.isEmpty()){
                input.append(QJsonObject{{"role", "assistant"}, {"content", text}});
            }
        }else if (type_of(block) == "tool_use"){
            input.append(QJsonObject{
                {"type", "function_call"},
                {"call_id", block.value("id").toString()},
                {"name", block.value("name").toString()},
                {"arguments", compact(block.value("input").toObject())},
            });
        }
        //  (What another AI thought means nothing here.)
    }
}

//  A limit that somebody set at OpenAI, for a project or for all of the account.
bool is_spending_limit(const QString& code){
    return code.endsWith("spend_limit_exceeded") || code.endsWith("usage_limit_exceeded") || code == "billing_hard_limit_reached";
}

//  OpenAI does not serve the country that the request comes from.
bool is_about_country(const QString& message, const QString& code){
    return code.contains("unsupported_country") || message.contains("country", Qt::CaseInsensitive);
}

QJsonArray input_of(const QJsonArray& messages){
    QJsonArray input;
    for (const QJsonValue& value : messages){
        const QJsonObject message = value.toObject();
        const QJsonValue content = message.value("content");
        if (!content.isArray()){
            input.append(QJsonObject{{"role", message.value("role").toString()}, {"content", content.toString()}});
            continue;
        }
        if (message.value("role").toString() == "assistant"){
            add_answer(input, content.toArray());
            continue;
        }
        QJsonArray parts;
        const auto say = [&]{
            if (!parts.isEmpty()){
                input.append(QJsonObject{{"role", "user"}, {"content", parts}});
                parts = QJsonArray();
            }
        };
        for (const QJsonValue& item : content.toArray()){
            const QJsonObject block = item.toObject();
            if (type_of(block) == "tool_result"){
                say();
                input.append(result_item(block));
                continue;
            }
            const QJsonObject part = input_part(block);
            if (!part.isEmpty()){
                parts.append(part);
            }
        }
        say();
    }
    return input;
}

}



const std::vector<ModelChoice>& openai_models(){
    static const std::vector<ModelChoice> MODELS = []{
        std::vector<ModelChoice> models;
        for (const Spec& spec : SPECS){
            models.push_back(ModelChoice{spec.id, spec.name, spec.line, facts_of(spec)});
        }
        return models;
    }();
    return MODELS;
}

ModelChoice openai_model(const QString& id){
    //  ("gpt-6.2-sol-2026-11-03": without its date.)
    static const QRegularExpression DATE("-\\d{4}-\\d{2}-\\d{2}$");
    const QString plain = QString(id).remove(DATE);
    ModelChoice model;
    model.id = id;
    model.name = id;
    if (const Spec* known = spec_of(plain)){
        if (plain == id){
            model.name = known->name;
        }
        model.line = known->line;
        model.facts = facts_of(*known);
        return model;
    }

    const Spec* like = std::end(OLDER) - 1;
    double version = 0;
    if (read_name(plain, model.line, version)){
        model.name = "GPT-" + QString::number(version) + " " + model.line.left(1).toUpper() + model.line.mid(1);
        for (const Spec& spec : SPECS){
            QString line;
            double known_version = 0;
            read_name(spec.id, line, known_version);
            //  (Older ones cost more than that.)
            if (line == model.line && version > known_version){
                like = &spec;
            }
        }
    }
    model.facts = facts_of(*like);
    model.facts.counted_like = like->name;
    return model;
}

bool is_openai_model_id(const QString& text){
    static const QRegularExpression ID(
        "^(ft:)?(gpt|chatgpt|codex|o\\d)[a-z0-9.:_-]*$", QRegularExpression::CaseInsensitiveOption
    );
    return ID.match(text).hasMatch();
}

OpenAiList read_openai_models(const QByteArray& body){
    OpenAiList list;
    for (const QJsonValue& value : QJsonDocument::fromJson(body).object().value("data").toArray()){
        const QString id = value.toObject().value("id").toString();
        if (!id.isEmpty()){
            list.ids.append(id);
        }
    }
    for (const Spec& spec : SPECS){
        QString line;
        double newest = 0;
        read_name(spec.id, line, newest);
        QString newer;
        for (const QString& id : list.ids){
            double version = 0;
            if (read_name(id, line, version) && line == QLatin1String(spec.line) && version > newest){
                newest = version;
                newer = id;
            }
        }
        if (list.ids.contains(QLatin1String(spec.id))){
            list.models.push_back(openai_model(spec.id));
        }
        if (!newer.isEmpty()){
            list.models.push_back(openai_model(newer));
        }
    }
    if (list.models.empty()){
        for (const Spec& spec : OLDER){
            if (list.ids.contains(QLatin1String(spec.id))){
                list.models.push_back(openai_model(spec.id));
            }
        }
    }
    return list;
}

std::vector<HttpHeader> openai_headers(const QString& key){
    return {
        {"authorization", "Bearer " + key.toUtf8()},
        {"content-type", "application/json"},
    };
}

std::shared_ptr<HttpCall> list_openai_models(
    HttpTransport& transport, const QString& key,
    std::function<void(const OpenAiList& list)> done
){
    HttpRequest request;
    request.url = QUrl(OPENAI_URL + QStringLiteral("/v1/models"));
    request.headers = openai_headers(key);
    request.idle_timeout_ms = 30000;
    return transport.send(request, nullptr, [done](const HttpResponse& response){
        OpenAiList list;
        if (response.ok()){
            list = read_openai_models(response.body);
        }else{
            const OpenAiError error = response.status == 0 || !response.error.isEmpty()
                ? OpenAiError{0, "network", response.error, QString()}
                : read_openai_error(response.status, response.body);
            //  (A key can be one that may only ask a model something.)
            if (error.type != "permission_error" || is_about_country(error.message, error.code)){
                list.error = openai_error_text(error.type, error.message, error.code);
                list.error_type = error.type;
            }
        }
        if (list.models.empty() && list.error.isEmpty()){
            list.models = openai_models();
        }
        done(list);
    });
}



OpenAiError openai_error(int status, const QJsonObject& error){
    OpenAiError read;
    read.status = status;
    read.message = error.value("message").toString();
    read.code = error.value("code").toString();
    const QString type = error.value("type").toString();
    const QString param = error.value("param").toString();
    if (!param.isEmpty() && !read.message.contains(param)){
        read.message += " (" + param + ")";
    }
    const auto is = [&](std::initializer_list<const char*> words){
        return std::any_of(words.begin(), words.end(), [&](const char* word){
            return read.code == QLatin1String(word) || type == QLatin1String(word);
        });
    };
    //  (Of a key that may not do everything: some of these come as a 401.)
    const bool may_not =
        read.code == "missing_scope" || read.message.contains("insufficient permissions", Qt::CaseInsensitive) ||
        read.message.contains("missing scopes", Qt::CaseInsensitive);
    if (
        is({"insufficient_quota", "credit_balance_exhausted", "billing_not_active"}) || is_spending_limit(read.code)
    ){
        //  (OpenAI says 429, as when it is asked too fast: but waiting does not
        //  help here.)
        read.type = "billing_error";
        read.status = 402;
    }else if (status == 429 || is({"rate_limit_exceeded", "slow_down"})){
        read.type = "rate_limit_error";
        read.status = 429;
    }else if (status >= 500 || is({"server_error", "server_is_overloaded"})){
        read.type = "overloaded_error";
        read.status = std::max(status, 500);
    }else if (status != 0 && may_not){
        read.type = "permission_error";
        read.status = 403;
    }else if (status == 401 || is({"invalid_api_key"})){
        read.type = "authentication_error";
        read.status = 401;
    }else if (status == 404 || is({"model_not_found"})){
        read.type = "not_found_error";
        read.status = 404;
    }else if (status == 403){
        read.type = "permission_error";
    }else{
        read.type = "invalid_request_error";
        read.status = status >= 400 ? status : 400;
    }
    return read;
}

OpenAiError read_openai_error(int status, const QByteArray& body){
    const QJsonObject object = QJsonDocument::fromJson(body).object();
    OpenAiError error = openai_error(status, object.value("error").toObject());
    if (error.message.isEmpty()){
        //  Not from the API itself (something in between): what it says, cut short.
        const QString detail = object.value("detail").toString();
        error.message = detail.isEmpty() ? QString::fromUtf8(body.left(300)).simplified() : detail;
    }
    return error;
}

QString openai_error_text(const QString& type, const QString& message, const QString& code){
    const QString lower = message.toLower();
    if (type == "network"){
        return tr_ui("No answer from OpenAI (%1). Check the internet connection, then try again.").arg(message);
    }
    if (type == "authentication_error"){
        return tr_ui("OpenAI did not accept the key. Check the key in the settings of this panel. (%1)").arg(message);
    }
    if (is_spending_limit(code)){
        return tr_ui("The spending limit that is set at OpenAI is reached. Change it there, or wait until it starts over. (%1)").arg(message);
    }
    if (type == "billing_error"){
        return tr_ui(
            "Your credit at OpenAI is used up, a limit of your account there is reached, or you did not buy credit yet "
            "(a ChatGPT plan does not pay for this). Look at Billing and Limits there, then try again. (%1)"
        ).arg(message);
    }
    if (lower.contains("must be verified") || lower.contains("verify organization")){
        return tr_ui(
            "OpenAI wants your organization there to be verified before it can use this model. Do that at OpenAI, or "
            "choose another model. (%1)"
        ).arg(message);
    }
    if (type == "rate_limit_error"){
        return tr_ui("OpenAI asks to slow down: the limit of your account is reached for the moment. Wait a little, then try again. (%1)").arg(message);
    }
    if (type == "overloaded_error" || type == "api_error" || type == "timeout_error"){
        return tr_ui("OpenAI is busy or out of order at the moment. Try again in a while. (%1)").arg(message);
    }
    if (code == "context_length_exceeded" || lower.contains("context window")){
        return tr_ui(
            "The conversation has become too large for this AI. Start a new one, or choose a model that takes in "
            "more. (%1)"
        ).arg(message);
    }
    if (type == "not_found_error"){
        return tr_ui("OpenAI does not know this model, or this key may not use it. Choose another one. (%1)").arg(message);
    }
    if (type == "permission_error"){
        return is_about_country(message, code)
            ? tr_ui("OpenAI is not available in your country. (%1)").arg(message)
            : tr_ui("OpenAI refused the request: this key may not do that. Make one there with all permissions. (%1)").arg(message);
    }
    return tr_ui("OpenAI reported an error: %1").arg(message);
}



QJsonObject openai_request(const QJsonObject& body){
    QJsonObject request{
        {"model", body.value("model")},
        {"stream", true},
        {"store", false},
        {"input", input_of(body.value("messages").toArray())},
    };
    if (body.contains("system")){
        request["instructions"] = body.value("system");
    }
    if (body.contains("max_tokens")){
        request["max_output_tokens"] = body.value("max_tokens");
    }
    const QJsonValue effort = body.value("output_config").toObject().value("effort");
    if (effort.isString()){
        request["reasoning"] = QJsonObject{{"effort", effort}};
    }
    QJsonArray tools;
    for (const QJsonValue& value : body.value("tools").toArray()){
        const QJsonObject tool = value.toObject();
        tools.append(QJsonObject{
            {"type", "function"},
            {"name", tool.value("name")},
            {"description", tool.value("description")},
            {"parameters", tool.value("input_schema")},
            //  (On, every field of a tool would have to be required.)
            {"strict", false},
        });
    }
    if (!tools.isEmpty()){
        request["tools"] = tools;
    }
    return request;
}



//  The stream.

void OpenAiStream::feed(const QByteArray& piece){
    m_buffer += piece;
    qsizetype position = 0;
    while (true){
        const qsizetype end = m_buffer.indexOf('\n', position);
        if (end < 0){
            break;
        }
        handle_line(m_buffer.mid(position, end - position));
        position = end + 1;
    }
    m_buffer.remove(0, position);
}

void OpenAiStream::finish(){
    handle_line(m_buffer);
    m_buffer.clear();
    //  An event without the empty line after it.
    handle_line(QByteArray());
}

void OpenAiStream::handle_line(const QByteArray& full){
    const QByteArray line = full.endsWith('\r') ? full.chopped(1) : full;
    if (line.isEmpty()){
        const QByteArray data = m_data;
        m_data.clear();
        const QJsonDocument document = QJsonDocument::fromJson(data);
        if (document.isObject()){
            handle_event(document.object());
        }
        return;
    }
    //  (Each event has its name in its data too.)
    if (line.startsWith("data:")){
        if (!m_data.isEmpty()){
            m_data += '\n';
        }
        m_data += line.mid(5).trimmed();
    }
}

void OpenAiStream::pass_on(const QJsonObject& event){
    m_out.feed("data: " + QJsonDocument(event).toJson(QJsonDocument::Compact) + "\n\n");
}

void OpenAiStream::begin(const QJsonObject& response){
    if (m_begun){
        return;
    }
    m_begun = true;
    pass_on(QJsonObject{
        {"type", "message_start"},
        {"message", QJsonObject{{"id", response.value("id")}, {"model", response.value("model")}}},
    });
}

OpenAiStream::Part& OpenAiStream::text_part(Place place){
    const auto found = m_parts.find(place);
    if (found != m_parts.end()){
        return found->second;
    }
    Part& part = m_parts.emplace(place, Part{m_next++}).first->second;
    pass_on(QJsonObject{
        {"type", "content_block_start"},
        {"index", part.index},
        {"content_block", QJsonObject{{"type", "text"}, {"text", ""}}},
    });
    return part;
}

void OpenAiStream::add_text(Place place, const QString& text){
    if (text.isEmpty()){
        return;
    }
    Part& part = text_part(place);
    //  (A text after another one is a paragraph of its own.)
    const QString shown = m_told && !part.told ? "\n\n" + text : text;
    part.told = true;
    m_told = true;
    pass_on(QJsonObject{
        {"type", "content_block_delta"},
        {"index", part.index},
        {"delta", QJsonObject{{"type", "text_delta"}, {"text", shown}}},
    });
}

OpenAiStream::Part& OpenAiStream::call_part(int place, const QJsonObject& call){
    const auto found = m_parts.find({place, -1});
    if (found != m_parts.end()){
        return found->second;
    }
    Part& part = m_parts.emplace(Place{place, -1}, Part{m_next++}).first->second;
    pass_on(QJsonObject{
        {"type", "content_block_start"},
        {"index", part.index},
        {"content_block", QJsonObject{
            {"type", "tool_use"},
            {"id", call.value("call_id")},
            {"name", call.value("name")},
            {"input", QJsonObject()},
        }},
    });
    return part;
}

void OpenAiStream::add_input(Part& part, const QString& json){
    if (json.isEmpty()){
        return;
    }
    part.told = true;
    pass_on(QJsonObject{
        {"type", "content_block_delta"},
        {"index", part.index},
        {"delta", QJsonObject{{"type", "input_json_delta"}, {"partial_json", json}}},
    });
}

void OpenAiStream::close(Part& part){
    if (!part.closed){
        part.closed = true;
        pass_on(QJsonObject{{"type", "content_block_stop"}, {"index", part.index}});
    }
}

void OpenAiStream::handle_event(const QJsonObject& event){
    const QString type = type_of(event);
    if (m_ended){
        return;
    }
    if (type == "error"){
        //  (Its words are in the event itself, or in an object in it.)
        const QJsonObject error = event.value("error").toObject();
        fail(error.isEmpty() ? event : error, QJsonObject());
        return;
    }
    if (!type.startsWith("response.")){
        return;
    }
    const QJsonObject response = event.value("response").toObject();
    begin(response);
    const int place = event.value("output_index").toInt();
    const Place text{place, event.value("content_index").toInt()};

    if (type == "response.output_text.delta" || type == "response.refusal.delta"){
        m_refused = m_refused || type == "response.refusal.delta";
        add_text(text, event.value("delta").toString());
    }else if (type == "response.output_item.added"){
        const QJsonObject item = event.value("item").toObject();
        if (type_of(item) == "function_call"){
            call_part(place, item);
        }
    }else if (type == "response.function_call_arguments.delta"){
        const auto part = m_parts.find({place, -1});
        if (part != m_parts.end()){
            add_input(part->second, event.value("delta").toString());
        }
    }else if (type == "response.output_item.done"){
        item_done(place, event.value("item").toObject());
    }else if (type == "response.completed" || type == "response.incomplete"){
        end(response, type == "response.completed");
    }else if (type == "response.failed"){
        fail(response.value("error").toObject(), response);
    }
    //  Others say what this program does not show, or what comes once more in one
    //  of these.
}

//  A part of the answer that is whole now.
void OpenAiStream::item_done(int place, const QJsonObject& item){
    if (item.isEmpty() || m_items.count(place) != 0){
        return;
    }
    m_items[place] = item;
    if (type_of(item) == "function_call"){
        Part& part = call_part(place, item);
        if (!part.told){
            add_input(part, item.value("arguments").toString());
        }
        close(part);
    }else if (type_of(item) == "message"){
        const QJsonArray content = item.value("content").toArray();
        for (int index = 0; index < (int)content.size(); index++){
            const QJsonObject said = content.at(index).toObject();
            const bool refusal = type_of(said) == "refusal";
            m_refused = m_refused || refusal;
            const auto part = m_parts.find({place, index});
            if (part == m_parts.end() || !part->second.told){
                add_text({place, index}, said.value(QLatin1String(refusal ? "refusal" : "text")).toString());
            }
            const auto told = m_parts.find({place, index});
            if (told != m_parts.end()){
                close(told->second);
            }
        }
    }
}

namespace{

//  What an answer used, as Claude's API says it.
QJsonObject usage_of(const QJsonObject& response){
    const QJsonObject usage = response.value("usage").toObject();
    const QJsonObject details = usage.value("input_tokens_details").toObject();
    const double cached = details.value("cached_tokens").toDouble();
    const double kept = details.value("cache_write_tokens").toDouble();
    return QJsonObject{
        {"input_tokens", std::max(0.0, usage.value("input_tokens").toDouble() - cached - kept)},
        {"cache_read_input_tokens", cached},
        {"cache_creation_input_tokens", kept},
        {"output_tokens", usage.value("output_tokens").toDouble()},
    };
}

}

void OpenAiStream::end(const QJsonObject& response, bool whole){
    const QJsonArray output = response.value("output").toArray();
    for (int place = 0; place < (int)output.size(); place++){
        item_done(place, output.at(place).toObject());
    }
    m_ended = true;

    bool called = false;
    bool fine = whole;
    QJsonArray items;
    for (const auto& entry : m_items){
        const QJsonObject& item = entry.second;
        items.append(item);
        if (type_of(item) == "function_call"){
            called = true;
            fine = fine && is_object(item.value("arguments").toString());
        }
    }
    //  (OpenAI refuses a thought without what came of it.)
    while (!items.isEmpty() && type_of(items.last().toObject()) == "reasoning"){
        items.removeLast();
    }

    //  How the answer has to go back with the next request, thoughts included.
    //  One that was cut off goes back as what came in of it. (An answer with
    //  nothing in it stays empty: the user is told.)
    if (!whole || !m_parts.empty()){
        const QString answer = fine ? compact(QJsonObject{{QLatin1String(ANSWER_KEY), items}}) : QString();
        pass_on(QJsonObject{
            {"type", "content_block_start"},
            {"index", 0},
            {"content_block", QJsonObject{{"type", "thinking"}, {"thinking", ""}, {"signature", answer}}},
        });
        pass_on(QJsonObject{{"type", "content_block_stop"}, {"index", 0}});
    }

    const QString reason = response.value("incomplete_details").toObject().value("reason").toString();
    pass_on(QJsonObject{
        {"type", "message_delta"},
        {"delta", QJsonObject{{"stop_reason",
            reason == "content_filter" || (m_refused && !called) ? "refusal" :
            !whole ? "max_tokens" :
            called ? "tool_use" : "end_turn"
        }}},
        {"usage", usage_of(response)},
    });
    pass_on(QJsonObject{{"type", "message_stop"}});
}

void OpenAiStream::fail(const QJsonObject& error, const QJsonObject& response){
    m_ended = true;
    m_error = openai_error(0, error);
    if (response.value("usage").isObject()){
        pass_on(QJsonObject{{"type", "message_delta"}, {"delta", QJsonObject()}, {"usage", usage_of(response)}});
    }
    pass_on(QJsonObject{
        {"type", "error"},
        {"error", QJsonObject{{"type", m_error.type}, {"message", m_error.message}, {"code", m_error.status}}},
    });
}



}
}
}

/*  AIPlaysAll Assistant: Self Test
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <deque>
#include <iterator>
#include <map>
#include <utility>
#include <cstdlib>
#include <QColor>
#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSslSocket>
#include <QStringList>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "AIPlaysAll/AIPlaysAll_Scrub.h"
#include "Assistant_Agent.h"
#include "Assistant_BrowserLogin.h"
#include "Assistant_Budget.h"
#include "Assistant_ChatGpt.h"
#include "Assistant_Claude.h"
#include "Assistant_Mcp.h"
#include "Assistant_Models.h"
#include "Assistant_OpenAi.h"
#include "Assistant_OpenRouter.h"
#include "Assistant_McpServer.h"
#include "Assistant_Play.h"
#include "Assistant_Settings.h"
#include "Assistant_Watch.h"
#include "Assistant_Workspace.h"
#include "Assistant_SelfTest.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


const char* const TestBackend::BASE_BRANCH = "main";
const char* const TestBackend::SOURCE_FILE =
    "SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp";
const char* const TestBackend::OPENROUTER_KEY = "sk-or-made-up-for-the-test";
const char* const TestBackend::OPENAI_KEY = "sk-proj-made-up-for-the-test";
const char* const TestBackend::CHATGPT_CLIENT = "client-of-the-test";
const char* const TestBackend::CHATGPT_NAME = "someone@example.com";


namespace{

//  What OpenRouter lists, as its documentation shows it: cut down to what the
//  program reads, with models that do not fit here among them.
const char* const OPENROUTER_MODELS = R"json({"data":[
{"id":"openai/gpt-6.2-sol","name":"OpenAI: GPT-6.2 Sol","context_length":400000,
 "architecture":{"input_modalities":["text","image","file"],"output_modalities":["text"]},
 "pricing":{"prompt":"0.000002","completion":"0.00001","input_cache_read":"0.0000001"},
 "top_provider":{"context_length":400000,"max_completion_tokens":128000},
 "supported_parameters":["max_tokens","reasoning","tools"],
 "reasoning":{"supported_efforts":["low","medium","high"]},
 "endpoints":["/api/v1/chat/completions","/api/v1/messages"]},
{"id":"google/gemini-test","name":"Google: Gemini Test","context_length":1000000,
 "architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"0.0000003","completion":"0.0000025"},
 "top_provider":{"max_completion_tokens":null},"supported_parameters":["tools"]},
{"id":"anthropic/claude-sonnet-5.6","name":"Anthropic: Claude Sonnet 5.6","context_length":1000000,
 "architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"0.000003","completion":"0.000015","input_cache_read":"0.0000003","input_cache_write":"0.00000375"},
 "top_provider":{"max_completion_tokens":64000},"supported_parameters":["tools","reasoning"]},
{"id":"maker/blind:free","name":"Maker: Blind (free)","context_length":32768,
 "architecture":{"input_modalities":["text"]},"pricing":{"prompt":"0","completion":"0"},"supported_parameters":["tools"]},
{"id":"maker/no-tools","name":"Maker: No tools","architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"0.000001","completion":"0.000001"},"supported_parameters":["max_tokens"]},
{"id":"maker/other-path","name":"Maker: Other path","architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"0.000001","completion":"0.000001"},"supported_parameters":["tools"],"endpoints":["/api/v1/responses"]},
{"id":"maker/gone","name":"Maker: Gone","architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"0.000001","completion":"0.000001"},"supported_parameters":["tools"],"expiration_date":"2026-01-31"},
{"id":"openrouter/auto","name":"Auto Router","architecture":{"input_modalities":["text","image"]},
 "pricing":{"prompt":"-1","completion":"-1"},"supported_parameters":["tools"]}
]})json";

//  And OpenAI: names alone, of all it sells.
const char* const OPENAI_MODELS = R"json({"object":"list","data":[
{"id":"gpt-6.2-sol","object":"model","created":1793000000,"owned_by":"system"},
{"id":"gpt-6-luna","object":"model"},{"id":"gpt-6-luna-2026-10-06","object":"model"},
{"id":"gpt-6.1-terra","object":"model"},{"id":"gpt-5.4","object":"model"},{"id":"gpt-5-sol","object":"model"},
{"id":"gpt-6.5-sol","object":"model"},{"id":"gpt-6.4-sol","object":"model"},{"id":"gpt-6.4-sol-pro","object":"model"},
{"id":"gpt-image-3","object":"model"},{"id":"text-embedding-3-large","object":"model"}
]})json";

//  What a ChatGPT plan has, which comes in another form.
const char* const CHATGPT_MODELS = R"json({"models":[
{"slug":"gpt-6.2-sol","display_name":"GPT-6.2 Sol","visibility":"list","input_modalities":["text","image"]},
{"slug":"gpt-6.1-terra","display_name":"GPT-6.1 Terra","visibility":"list"},
{"slug":"gpt-6-blind","display_name":"","visibility":"list","input_modalities":["text"]},
{"slug":"gpt-6-inside","display_name":"GPT-6 Inside","visibility":"hide"}
]})json";

//  What OpenAI gives to who signed in. "claims": of whom it is.
QByteArray base64_of_url(const QByteArray& bytes){
    return bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}
QString made_up_token(const QJsonObject& claims){
    return QString::fromLatin1(
        base64_of_url("{\"alg\":\"RS256\"}") + "." +
        base64_of_url(QJsonDocument(claims).toJson(QJsonDocument::Compact)) + "." + base64_of_url("no signature")
    );
}
QJsonObject claims_for(const QString& client, const QString& user, const QByteArray& nonce){
    return QJsonObject{
        {"iss", "https://auth.openai.com"}, {"aud", client}, {"sub", user}, {"email", TestBackend::CHATGPT_NAME},
        {"exp", QDateTime::currentSecsSinceEpoch() + 3600}, {"nonce", QString::fromLatin1(nonce)},
    };
}
QJsonObject chatgpt_tokens(const QString& access, const QString& refresh, const QString& identity){
    QJsonObject answer{
        {"access_token", access}, {"token_type", "Bearer"}, {"expires_in", 3600},
        {"scope", "openid profile email offline_access resource.invoke chatgpt.tokens.use.direct"},
    };
    if (!refresh.isEmpty()){
        answer["refresh_token"] = refresh;
    }
    if (!identity.isEmpty()){
        answer["id_token"] = identity;
    }
    return answer;
}
//  The fields of a form.
QUrlQuery form_of(const QByteArray& body){
    return QUrlQuery(QString::fromLatin1(body));
}
QString field_of(const QUrlQuery& form, const char* name){
    return form.queryItemValue(QLatin1String(name), QUrl::FullyDecoded);
}

const char* const TEST_REPOSITORY = "/repos/MajorLOL/AIPlaysAll";

//  One answer of the Messages API as it streams in.
QByteArray make_stream(const QJsonArray& blocks, const QString& stop_reason){
    QByteArray stream;
    const auto event = [&](const char* name, const QJsonObject& data){
        stream += "event: ";
        stream += name;
        stream += "\ndata: " + QJsonDocument(data).toJson(QJsonDocument::Compact) + "\n\n";
    };
    event("message_start", QJsonObject{{"type", "message_start"}, {"message", QJsonObject{
        {"id", "msg_test"}, {"type", "message"}, {"role", "assistant"}, {"content", QJsonArray()},
        {"model", "claude-sonnet-5-5"},
        {"usage", QJsonObject{
            {"input_tokens", 1800}, {"cache_read_input_tokens", 3100},
            {"cache_creation_input_tokens", 400}, {"output_tokens", 1},
        }},
    }}});
    int index = 0;
    for (const QJsonValue& value : blocks){
        const QJsonObject block = value.toObject();
        if (block.value("type").toString() == "text"){
            event("content_block_start", QJsonObject{
                {"type", "content_block_start"}, {"index", index},
                {"content_block", QJsonObject{{"type", "text"}, {"text", ""}}},
            });
            const QString text = block.value("text").toString();
            for (qsizetype at = 0; at < text.size(); at += 24){
                event("content_block_delta", QJsonObject{
                    {"type", "content_block_delta"}, {"index", index},
                    {"delta", QJsonObject{{"type", "text_delta"}, {"text", text.mid(at, 24)}}},
                });
            }
        }else{
            event("content_block_start", QJsonObject{
                {"type", "content_block_start"}, {"index", index},
                {"content_block", QJsonObject{
                    {"type", "tool_use"}, {"id", block.value("id")}, {"name", block.value("name")},
                    {"input", QJsonObject()},
                }},
            });
            const QString json = QString::fromUtf8(
                QJsonDocument(block.value("input").toObject()).toJson(QJsonDocument::Compact)
            );
            for (qsizetype at = 0; at < json.size(); at += 40){
                event("content_block_delta", QJsonObject{
                    {"type", "content_block_delta"}, {"index", index},
                    {"delta", QJsonObject{{"type", "input_json_delta"}, {"partial_json", json.mid(at, 40)}}},
                });
            }
        }
        event("content_block_stop", QJsonObject{{"type", "content_block_stop"}, {"index", index}});
        index++;
    }
    event("message_delta", QJsonObject{
        {"type", "message_delta"},
        {"delta", QJsonObject{{"stop_reason", stop_reason}}},
        {"usage", QJsonObject{{"output_tokens", 240}}},
    });
    event("message_stop", QJsonObject{{"type", "message_stop"}});
    return stream;
}

//  One answer of OpenAI's Responses API as it streams in: first what the model
//  thought, then the same blocks as above. Without "deltas" each comes whole.
QByteArray make_openai_stream(const QJsonArray& blocks, bool deltas = true){
    QByteArray stream;
    int number = 0;
    const auto event = [&](const QString& type, QJsonObject data){
        data["type"] = type;
        data["sequence_number"] = number++;
        stream += "event: " + type.toUtf8() + "\ndata: " + QJsonDocument(data).toJson(QJsonDocument::Compact) + "\n\n";
    };
    const auto in_pieces = [&](const QString& type, int place, const QString& text){
        for (qsizetype at = 0; deltas && at < text.size(); at += 24){
            event(type, QJsonObject{{"output_index", place}, {"content_index", 0}, {"delta", text.mid(at, 24)}});
        }
    };
    QJsonObject response{
        {"id", "resp_test"}, {"object", "response"}, {"status", "in_progress"}, {"model", "gpt-6.2-sol"},
        {"output", QJsonArray()}, {"usage", QJsonValue()}, {"error", QJsonValue()}, {"incomplete_details", QJsonValue()},
    };
    event("response.created", QJsonObject{{"response", response}});
    event("response.in_progress", QJsonObject{{"response", response}});
    QJsonArray output{QJsonObject{
        {"type", "reasoning"}, {"id", "rs_1"}, {"summary", QJsonArray()}, {"encrypted_content", "thought-of-gpt"},
    }};
    if (deltas){
        event("response.output_item.added", QJsonObject{{"output_index", 0}, {"item", output.at(0)}});
        event("response.output_item.done", QJsonObject{{"output_index", 0}, {"item", output.at(0)}});
    }
    for (const QJsonValue& value : blocks){
        const QJsonObject block = value.toObject();
        const int place = (int)output.size();
        const QString id = "item_" + QString::number(place);
        QJsonObject item;
        if (block.value("type").toString() == "text"){
            item = QJsonObject{
                {"type", "message"}, {"id", id}, {"status", "in_progress"}, {"role", "assistant"}, {"content", QJsonArray()},
            };
        }else{
            item = QJsonObject{
                {"type", "function_call"}, {"id", id}, {"status", "in_progress"}, {"call_id", block.value("id")},
                {"name", block.value("name")}, {"arguments", ""},
            };
        }
        if (deltas){
            event("response.output_item.added", QJsonObject{{"output_index", place}, {"item", item}});
        }
        if (block.value("type").toString() == "text"){
            in_pieces("response.output_text.delta", place, block.value("text").toString());
            item["content"] = QJsonArray{QJsonObject{
                {"type", "output_text"}, {"text", block.value("text")}, {"annotations", QJsonArray()},
            }};
        }else{
            const QString json = QString::fromUtf8(
                QJsonDocument(block.value("input").toObject()).toJson(QJsonDocument::Compact)
            );
            in_pieces("response.function_call_arguments.delta", place, json);
            item["arguments"] = json;
        }
        item["status"] = "completed";
        output.append(item);
        if (deltas){
            event("response.output_item.done", QJsonObject{{"output_index", place}, {"item", item}});
        }
    }
    response["status"] = "completed";
    response["output"] = output;
    response["usage"] = QJsonObject{
        {"input_tokens", 5300},
        {"input_tokens_details", QJsonObject{{"cached_tokens", 3100}, {"cache_write_tokens", 400}}},
        {"output_tokens", 240},
        {"output_tokens_details", QJsonObject{{"reasoning_tokens", 128}}},
        {"total_tokens", 5540},
    };
    event("response.completed", QJsonObject{{"response", response}});
    return stream;
}

HttpResponse json_response(int status, const QJsonValue& value){
    HttpResponse response;
    response.status = status;
    response.body = value.isArray()
        ? QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)
        : QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact);
    return response;
}

HttpResponse not_found(){
    return json_response(404, QJsonObject{{"message", "Not Found"}});
}

}



struct TestBackend::Data{
    //  Claude, or the other AI that is asked: the answers to come.
    struct Answer{
        QJsonArray blocks;
        QString stop_reason;
    };
    std::deque<Answer> answers;
    //  The next one, as a stream of Claude's API or of OpenAI's.
    QByteArray next_answer(bool openai = false){
        const Answer next = answers.front();
        answers.pop_front();
        return openai ? make_openai_stream(next.blocks) : make_stream(next.blocks, next.stop_reason);
    }
    int claude_requests = 0;
    QByteArray last_request;
    //  What the page of signing in brought along, and what its models got.
    QByteArray openrouter_challenge;
    std::vector<QByteArray> openrouter_requests;
    std::vector<QByteArray> openai_requests;
    QByteArray chatgpt_challenge;
    QByteArray chatgpt_nonce;
    //  The number of the tokens that work now. 0: none.
    int chatgpt_token = 0;
    QString chatgpt_ended;
    std::vector<QByteArray> chatgpt_requests;
    int next_call = 1;

    //  GitHub: files by their id, the files of each tree, the commits, and
    //  where each branch is.
    struct Commit{
        QString tree;
        QString parent;
    };
    std::map<QString, QByteArray> blobs;
    std::map<QString, std::map<QString, QString>> trees;
    std::map<QString, Commit> commits;
    std::map<QString, QString> refs;
    int counter = 0;

    QString new_id(const QByteArray& of){
        counter++;
        return QString::fromLatin1(
            QCryptographicHash::hash(of + QByteArray::number(counter), QCryptographicHash::Sha1).toHex()
        );
    }
    QString add_blob(const QByteArray& bytes){
        const QString id = QString::fromLatin1(
            QCryptographicHash::hash("blob " + bytes, QCryptographicHash::Sha1).toHex()
        );
        blobs[id] = bytes;
        return id;
    }
    const std::map<QString, QString>* files_of(const QString& commit) const{
        const auto entry = commits.find(commit);
        if (entry == commits.end()){
            return nullptr;
        }
        const auto tree = trees.find(entry->second.tree);
        return tree == trees.end() ? nullptr : &tree->second;
    }

    //  OpenRouter, with the key that signing in gives.
    HttpResponse answer_openrouter(const HttpRequest& request, const QString& path, QByteArray& stream){
        HttpResponse response;
        response.status = 200;
        if (path == "/api/v1/models"){
            response.body = OPENROUTER_MODELS;
            return response;
        }
        if (path == "/api/v1/auth/keys"){
            const QJsonObject body = QJsonDocument::fromJson(request.body).object();
            const QByteArray verifier = body.value("code_verifier").toString().toLatin1();
            if (
                body.value("code").toString() != "a+code" ||
                openrouter_challenge.isEmpty() || BrowserLogin::challenge_of(verifier) != openrouter_challenge
            ){
                return json_response(403, QJsonObject{{"error", QJsonObject{{"message", "Invalid code"}, {"code", 403}}}});
            }
            return json_response(200, QJsonObject{{"key", TestBackend::OPENROUTER_KEY}});
        }
        const bool has_key = std::any_of(request.headers.begin(), request.headers.end(), [](const HttpHeader& header){
            return header.name == "authorization" && header.value == QByteArray("Bearer ") + TestBackend::OPENROUTER_KEY;
        });
        if (!has_key){
            return json_response(401, QJsonObject{{"error", QJsonObject{{"message", "User not found."}, {"code", 401}}}});
        }
        if (path == "/api/v1/key"){
            return json_response(200, QJsonObject{{"data", QJsonObject{{"limit_remaining", 4.5}, {"is_free_tier", false}}}});
        }
        openrouter_requests.push_back(request.body);
        if (path != "/api/v1/messages" || answers.empty()){
            return json_response(400, QJsonObject{{"error", QJsonObject{{"message", "The test has no answer left."}}}});
        }
        stream = next_answer();
        return response;
    }

    //  Signing in with ChatGPT: each token works until the next one is asked for.
    QString chatgpt_name(const char* kind) const{
        return QString(kind) + "-" + QString::number(chatgpt_token);
    }
    HttpResponse answer_sign_in(const HttpRequest& request, const QString& path){
        if (path == "/.well-known/openid-configuration"){
            return json_response(200, QJsonObject{{"revocation_endpoint", "https://auth.openai.com/api/accounts/oauth/revoke"}});
        }
        const QUrlQuery form = form_of(request.body);
        if (path == "/api/accounts/oauth/revoke" && field_of(form, "token") == chatgpt_name("refresh")){
            chatgpt_token = 0;
            return json_response(200, QJsonObject());
        }
        if (path != "/api/accounts/oauth/token" || field_of(form, "client_id") != TestBackend::CHATGPT_CLIENT){
            return json_response(400, QJsonObject{{"error", "invalid_client"}});
        }
        QString identity;
        if (field_of(form, "grant_type") == "authorization_code"){
            if (
                field_of(form, "code") != "a+code" || chatgpt_challenge.isEmpty() ||
                BrowserLogin::challenge_of(field_of(form, "code_verifier").toLatin1()) != chatgpt_challenge ||
                !field_of(form, "redirect_uri").startsWith("http://127.0.0.1:")
            ){
                return json_response(400, QJsonObject{{"error", "invalid_grant"}});
            }
            identity = made_up_token(claims_for(TestBackend::CHATGPT_CLIENT, "user-1", chatgpt_nonce));
        }else if (chatgpt_token == 0 || field_of(form, "refresh_token") != chatgpt_name("refresh")){
            return json_response(400, QJsonObject{{"error", "invalid_grant"}});
        }
        chatgpt_token++;
        return json_response(200, chatgpt_tokens(chatgpt_name("access"), chatgpt_name("refresh"), identity));
    }
    //  And its models: a request has to be as the plan takes it.
    HttpResponse answer_chatgpt(const HttpRequest& request, const QString& path, QByteArray& stream){
        HttpResponse response;
        response.status = 200;
        if (path == "/v1/models"){
            response.body = CHATGPT_MODELS;
            return response;
        }
        chatgpt_requests.push_back(request.body);
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        const QJsonArray tools = body.value("tools").toArray();
        if (
            path != "/v1/responses" || answers.empty() || body.contains("max_output_tokens") || body.value("store").toBool(true) ||
            (!tools.isEmpty() && tools.at(0).toObject().value("type").toString() != "namespace")
        ){
            return json_response(400, QJsonObject{{"error", QJsonObject{
                {"message", "Not for a plan."}, {"type", "invalid_request_error"},
                {"code", "subscription_sharing_unsupported_capability"},
            }}});
        }
        stream = next_answer(true);
        return response;
    }

    //  OpenAI, with its key.
    HttpResponse answer_openai(const HttpRequest& request, const QString& path, QByteArray& stream){
        const auto error = [](int status, const char* message, const char* type, const char* code){
            return json_response(status, QJsonObject{{"error", QJsonObject{
                {"message", message}, {"type", type}, {"param", QJsonValue()}, {"code", code},
            }}});
        };
        const auto has = [&](const QString& key){
            return std::any_of(request.headers.begin(), request.headers.end(), [&](const HttpHeader& header){
                return header.name == "authorization" && header.value == "Bearer " + key.toLatin1();
            });
        };
        if (chatgpt_token > 0 && has(chatgpt_name("access")) && chatgpt_name("access") != chatgpt_ended){
            return answer_chatgpt(request, path, stream);
        }
        if (!has(TestBackend::OPENAI_KEY)){
            return error(401, "Incorrect API key provided: sk-wrong.", "invalid_request_error", "invalid_api_key");
        }
        HttpResponse response;
        response.status = 200;
        if (path == "/v1/models"){
            response.body = OPENAI_MODELS;
            return response;
        }
        openai_requests.push_back(request.body);
        if (path != "/v1/responses" || answers.empty()){
            return error(400, "The test has no answer left.", "invalid_request_error", "");
        }
        stream = next_answer(true);
        return response;
    }

    //  The answer to a request. For Claude's, "stream" gets the answer.
    HttpResponse answer(const HttpRequest& request, QByteArray& stream){
        const QString host = request.url.host();
        QString path = request.url.path(QUrl::FullyDecoded);
        const QString method = QString::fromLatin1(request.method);

        if (host == "api.anthropic.com"){
            claude_requests++;
            last_request = request.body;
            HttpResponse response;
            if (answers.empty()){
                return json_response(500, QJsonObject{
                    {"type", "error"},
                    {"error", QJsonObject{{"type", "api_error"}, {"message", "The test has no answer left."}}},
                });
            }
            response.status = 200;
            stream = next_answer();
            return response;
        }
        if (host == "api.openai.com"){
            return answer_openai(request, path, stream);
        }
        if (host == "auth.openai.com"){
            return answer_sign_in(request, path);
        }
        if (host == "openrouter.ai"){
            return answer_openrouter(request, path, stream);
        }
        if (host == "raw.githubusercontent.com"){
            //  /owner/repository/commit/path
            const QString commit = path.section('/', 3, 3);
            const QString file = path.section('/', 4);
            const std::map<QString, QString>* files = files_of(commit);
            HttpResponse response;
            if (files == nullptr || files->find(file) == files->end()){
                response.status = 404;
                return response;
            }
            response.status = 200;
            response.body = blobs[files->at(file)];
            return response;
        }
        if (host != "api.github.com" || !path.startsWith(QLatin1String(TEST_REPOSITORY))){
            return not_found();
        }
        path = path.mid(QString::fromLatin1(TEST_REPOSITORY).size());
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();

        if (method == "GET" && path.startsWith("/git/ref/heads/")){
            const QString branch = path.mid(QString("/git/ref/heads/").size());
            const auto ref = refs.find(branch);
            if (ref == refs.end()){
                return not_found();
            }
            return json_response(200, QJsonObject{{"object", QJsonObject{{"sha", ref->second}}}});
        }
        if (method == "GET" && path.startsWith("/git/trees/")){
            const std::map<QString, QString>* files = files_of(path.mid(QString("/git/trees/").size()));
            if (files == nullptr){
                return not_found();
            }
            QJsonArray entries;
            for (const auto& file : *files){
                entries.append(QJsonObject{
                    {"path", file.first}, {"mode", "100644"}, {"type", "blob"}, {"sha", file.second},
                    {"size", (double)blobs[file.second].size()},
                });
            }
            return json_response(200, QJsonObject{{"tree", entries}, {"truncated", false}});
        }
        if (method == "GET" && path.startsWith("/contents/")){
            const QString commit = QUrlQuery(request.url).queryItemValue("ref");
            const std::map<QString, QString>* files = files_of(commit);
            const QString file = path.mid(QString("/contents/").size());
            HttpResponse response;
            if (files == nullptr || files->find(file) == files->end()){
                return not_found();
            }
            response.status = 200;
            response.body = blobs[files->at(file)];
            return response;
        }
        if (method == "GET" && path.startsWith("/git/commits/")){
            const auto commit = commits.find(path.mid(QString("/git/commits/").size()));
            if (commit == commits.end()){
                return not_found();
            }
            return json_response(200, QJsonObject{{"tree", QJsonObject{{"sha", commit->second.tree}}}});
        }
        if (method == "POST" && path == "/git/blobs"){
            const QString id = add_blob(QByteArray::fromBase64(body.value("content").toString().toLatin1()));
            return json_response(201, QJsonObject{{"sha", id}});
        }
        if (method == "POST" && path == "/git/trees"){
            const auto base = trees.find(body.value("base_tree").toString());
            if (base == trees.end()){
                return json_response(422, QJsonObject{{"message", "base_tree is not a tree"}});
            }
            std::map<QString, QString> files = base->second;
            for (const QJsonValue& value : body.value("tree").toArray()){
                const QJsonObject entry = value.toObject();
                files[entry.value("path").toString()] = entry.value("sha").toString();
            }
            const QString id = new_id("tree");
            trees[id] = std::move(files);
            return json_response(201, QJsonObject{{"sha", id}});
        }
        if (method == "POST" && path == "/git/commits"){
            Commit commit;
            commit.tree = body.value("tree").toString();
            commit.parent = body.value("parents").toArray().first().toString();
            if (trees.find(commit.tree) == trees.end() || commits.find(commit.parent) == commits.end()){
                return json_response(422, QJsonObject{{"message", "Not a tree or not a commit"}});
            }
            const QString id = new_id("commit");
            commits[id] = commit;
            return json_response(201, QJsonObject{{"sha", id}});
        }
        if (method == "POST" && path == "/git/refs"){
            const QString branch = body.value("ref").toString().mid(QString("refs/heads/").size());
            if (branch.isEmpty() || refs.find(branch) != refs.end()){
                return json_response(422, QJsonObject{{"message", "Reference already exists"}});
            }
            refs[branch] = body.value("sha").toString();
            return json_response(201, QJsonObject{{"ref", body.value("ref")}});
        }
        if (method == "PATCH" && path.startsWith("/git/refs/heads/")){
            const QString branch = path.mid(QString("/git/refs/heads/").size());
            if (refs.find(branch) == refs.end()){
                return not_found();
            }
            refs[branch] = body.value("sha").toString();
            return json_response(200, QJsonObject{{"ref", "refs/heads/" + branch}});
        }
        if (method == "GET" && path.startsWith("/compare/")){
            return json_response(200, QJsonObject{{"ahead_by", 0}, {"behind_by", 0}, {"files", QJsonArray()}});
        }
        return not_found();
    }
};


namespace{

class TestCall : public HttpCall{
public:
    virtual void abort() override{
        aborted = true;
    }
    bool aborted = false;
};

class TestTransport : public HttpTransport{
public:
    explicit TestTransport(std::shared_ptr<TestBackend::Data> data)
        : m_data(std::move(data))
    {}

    virtual std::shared_ptr<HttpCall> send(
        const HttpRequest& request, DataHandler on_data, DoneHandler on_done
    ) override{
        std::shared_ptr<TestCall> call = std::make_shared<TestCall>();
        QByteArray stream;
        const HttpResponse response = m_data->answer(request, stream);
        //  As the network: the answer comes from the event loop.
        QTimer::singleShot(0, &m_context, [call, response, stream, on_data, on_done]{
            if (call->aborted){
                return;
            }
            if (on_data && !stream.isEmpty()){
                //  In pieces, as a stream comes in.
                for (qsizetype at = 0; at < stream.size() && !call->aborted; at += 300){
                    on_data(stream.mid(at, 300));
                }
            }
            if (!call->aborted && on_done){
                HttpResponse whole = response;
                if (!on_data){
                    whole.body += stream;
                }
                on_done(whole);
            }
        });
        return call;
    }

private:
    std::shared_ptr<TestBackend::Data> m_data;
    QObject m_context;
};

//  One that gives what it is told to: first the errors, then the stream.
class ScriptedTransport : public HttpTransport{
public:
    virtual std::shared_ptr<HttpCall> send(const HttpRequest& request, DataHandler on_data, DoneHandler on_done) override{
        requests.push_back(request);
        HttpResponse response;
        response.status = 200;
        QByteArray answer = stream;
        if (!errors.empty()){
            response.status = errors.front().first;
            response.body = errors.front().second;
            errors.erase(errors.begin());
            answer.clear();
        }
        QTimer::singleShot(0, &m_context, [answer, response, on_data, on_done]{
            if (on_data && !answer.isEmpty()){
                on_data(answer);
            }
            on_done(response);
        });
        return std::make_shared<TestCall>();
    }
    QByteArray stream;
    std::vector<HttpRequest> requests;
    std::vector<std::pair<int, QByteArray>> errors;

private:
    QObject m_context;
};

}


TestBackend::TestBackend()
    : m_data(std::make_shared<Data>())
{
    //  A repository with one source file and the list of files to build.
    QByteArray source = "/*  Pokemon FRLG Autostory\r\n *\r\n */\r\n\r\nnamespace PokemonAutomation{\r\n\r\n";
    for (int line = 1; line <= 36; line++){
        source += "//  Line " + QByteArray::number(line) + " of the test's source file.\r\n";
    }
    source +=
        "            if (league_again_losses > 6){\r\n"
        "                throw UserSetupError(env.logger(), \"The League was lost seven times in a row.\");\r\n"
        "            }\r\n"
        "\r\n}\r\n";
    std::map<QString, QString> files;
    files[QString::fromLatin1(SOURCE_FILE)] = m_data->add_blob(source);
    files["SerialPrograms/cmake/SourceFiles.cmake"] = m_data->add_blob(
        "    Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp\r\n"
    );
    const QString tree = m_data->new_id("tree");
    m_data->trees[tree] = files;
    const QString commit = m_data->new_id("commit");
    m_data->commits[commit] = Data::Commit{tree, QString()};
    m_data->refs[QString::fromLatin1(BASE_BRANCH)] = commit;
}

TestBackend::~TestBackend() = default;

std::unique_ptr<HttpTransport> TestBackend::make_transport(){
    return std::make_unique<TestTransport>(m_data);
}

void TestBackend::claude_calls(const QString& tool, const QJsonObject& input, const QString& text_before){
    QJsonArray blocks;
    if (!text_before.isEmpty()){
        blocks.append(QJsonObject{{"type", "text"}, {"text", text_before}});
    }
    blocks.append(QJsonObject{
        {"type", "tool_use"},
        {"id", "toolu_test_" + QString::number(m_data->next_call++)},
        {"name", tool},
        {"input", input},
    });
    m_data->answers.push_back(Data::Answer{blocks, "tool_use"});
}

void TestBackend::claude_calls_at_once(const std::vector<std::pair<QString, QJsonObject>>& calls){
    QJsonArray blocks;
    for (const auto& call : calls){
        blocks.append(QJsonObject{
            {"type", "tool_use"},
            {"id", "toolu_test_" + QString::number(m_data->next_call++)},
            {"name", call.first},
            {"input", call.second},
        });
    }
    m_data->answers.push_back(Data::Answer{blocks, "tool_use"});
}

void TestBackend::claude_says(const QString& text){
    m_data->answers.push_back(Data::Answer{QJsonArray{QJsonObject{{"type", "text"}, {"text", text}}}, "end_turn"});
}

bool TestBackend::has_branch(const QString& branch) const{
    return m_data->refs.find(branch) != m_data->refs.end();
}

QByteArray TestBackend::file_on(const QString& branch, const QString& path) const{
    const auto ref = m_data->refs.find(branch);
    if (ref == m_data->refs.end()){
        return QByteArray();
    }
    const std::map<QString, QString>* files = m_data->files_of(ref->second);
    if (files == nullptr || files->find(path) == files->end()){
        return QByteArray();
    }
    return m_data->blobs[files->at(path)];
}

int TestBackend::requests_to_claude() const{
    return m_data->claude_requests;
}
QByteArray TestBackend::last_request() const{
    return m_data->last_request;
}

void TestBackend::signs_in_with(const QUrl& page){
    const QUrlQuery query(page);
    const QByteArray challenge = field_of(query, "code_challenge").toLatin1();
    if (page.host() == "openrouter.ai"){
        m_data->openrouter_challenge = challenge;
        return;
    }
    m_data->chatgpt_challenge = challenge;
    m_data->chatgpt_nonce = field_of(query, "nonce").toLatin1();
}

std::vector<QByteArray> TestBackend::requests_to_openrouter() const{
    return m_data->openrouter_requests;
}

std::vector<QByteArray> TestBackend::requests_to_openai() const{
    return m_data->openai_requests;
}

std::vector<QByteArray> TestBackend::requests_to_chatgpt() const{
    return m_data->chatgpt_requests;
}

void TestBackend::ends_chatgpt_token(){
    //  (Only who has the token to renew with gets the next one.)
    m_data->chatgpt_ended = m_data->chatgpt_name("access");
}



//  The checks.

namespace{

//  A stream as the documentation of the API shows it: some text, then a
//  tool call whose input comes in pieces.
const char* const DOCUMENTED_STREAM = R"sse(event: message_start
data: {"type":"message_start","message":{"id":"msg_014p7gG3wDgGV9EUtLvnow3U","type":"message","role":"assistant","model":"claude-opus-5","stop_sequence":null,"usage":{"input_tokens":472,"output_tokens":2},"content":[],"stop_reason":null}}

event: content_block_start
data: {"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}}

event: ping
data: {"type": "ping"}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"Okay"}}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":", let's check"}}

event: content_block_stop
data: {"type":"content_block_stop","index":0}

event: content_block_start
data: {"type":"content_block_start","index":1,"content_block":{"type":"tool_use","id":"toolu_01T1x1fJ34qAmk2tNTrN7Up6","name":"get_weather","input":{}}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":"{\"location\":"}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":" \"San"}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":" Francisco, CA\"}"}}

event: content_block_stop
data: {"type":"content_block_stop","index":1}

event: message_delta
data: {"type":"message_delta","delta":{"stop_reason":"tool_use","stop_sequence":null},"usage":{"output_tokens":89}}

event: message_stop
data: {"type":"message_stop"}

)sse";

//  An answer that starts with a thinking block, as the current models send
//  it: no text in it, and a signature that has to go back unchanged.
const char* const THINKING_STREAM = R"sse(event: message_start
data: {"type":"message_start","message":{"id":"msg_01","type":"message","role":"assistant","content":[],"model":"claude-sonnet-5-5","usage":{"input_tokens":10,"cache_read_input_tokens":900,"cache_creation_input_tokens":50,"output_tokens":1}}}

event: content_block_start
data: {"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":"","signature":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"thinking_delta","thinking":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"signature_delta","signature":"EqQBCgIYAhIM1gbcDa9GJwZA2b3hGgxBdjrkzLoky3dl1pkiMOYds"}}

event: content_block_stop
data: {"type":"content_block_stop","index":0}

event: content_block_start
data: {"type":"content_block_start","index":1,"content_block":{"type":"text","text":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"It is **21**."}}

event: content_block_stop
data: {"type":"content_block_stop","index":1}

event: message_delta
data: {"type":"message_delta","delta":{"stop_reason":"end_turn","stop_sequence":null},"usage":{"output_tokens":40}}

event: message_stop
data: {"type":"message_stop"}

)sse";

//  An answer with a remark, a note between the tool calls (in a thinking block,
//  as the models of Models::NOTES_IN_THINKING send it), and a call.
const char* const NOTE_STREAM = R"sse(event: message_start
data: {"type":"message_start","message":{"id":"msg_01","type":"message","role":"assistant","content":[],"model":"claude-sonnet-5-6","usage":{"input_tokens":10,"output_tokens":1}}}

event: content_block_start
data: {"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":"","signature":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"thinking_delta","thinking":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":0,"delta":{"type":"signature_delta","signature":"thought"}}

event: content_block_stop
data: {"type":"content_block_stop","index":0}

event: content_block_start
data: {"type":"content_block_start","index":1,"content_block":{"type":"text","text":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"The door"}}

event: content_block_delta
data: {"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":" is locked."}}

event: content_block_stop
data: {"type":"content_block_stop","index":1}

event: content_block_start
data: {"type":"content_block_start","index":2,"content_block":{"type":"thinking","thinking":"","signature":""}}

event: content_block_delta
data: {"type":"content_block_delta","index":2,"delta":{"type":"thinking_delta","thinking":"The clerk spoke of a key. "}}

event: content_block_delta
data: {"type":"content_block_delta","index":2,"delta":{"type":"thinking_delta","thinking":"I look for it upstairs."}}

event: content_block_delta
data: {"type":"content_block_delta","index":2,"delta":{"type":"signature_delta","signature":"noted"}}

event: content_block_stop
data: {"type":"content_block_stop","index":2}

event: content_block_start
data: {"type":"content_block_start","index":3,"content_block":{"type":"tool_use","id":"toolu_01","name":"press","input":{}}}

event: content_block_stop
data: {"type":"content_block_stop","index":3}

event: message_delta
data: {"type":"message_delta","delta":{"stop_reason":"tool_use","stop_sequence":null},"usage":{"output_tokens":40}}

event: message_stop
data: {"type":"message_stop"}

)sse";

bool has_no_picture_inside(const QJsonArray& messages){
    for (const QJsonValue& message : messages){
        for (const QJsonValue& block : message.toObject().value("content").toArray()){
            for (const QJsonValue& part : block.toObject().value("content").toArray()){
                if (part.toObject().value("type").toString() == "image"){
                    return false;
                }
            }
        }
    }
    return true;
}

bool about_equal(double a, double b){
    const double difference = a - b;
    return difference < 1e-9 && difference > -1e-9;
}

}


CheckResult run_checks(const QString& folder, const std::function<void(const QString& line)>& report){
    CheckResult result;
    const auto check = [&](bool ok, const char* what){
        result.checks++;
        if (!ok){
            result.failed++;
            if (report){
                report(QString::fromLatin1(what));
            }
        }
    };

    //  Claude and GitHub are only reached over a secure connection: the
    //  build has to bring along what Qt needs for one.
    check(QSslSocket::supportsSsl(), "secure connections (TLS) can be made");

    //  The API's stream, whole and cut into pieces of several sizes.
    for (int size : {1, 7, 4096}){
        MessageStream stream;
        QString text;
        QString tool;
        stream.on_text = [&](const QString& more){
            text += more;
        };
        stream.on_tool = [&](const QString& name){
            tool = name;
        };
        //  With the line ends of a stream, whatever those of this file are.
        QByteArray data(DOCUMENTED_STREAM);
        data.replace("\r\n", "\n");
        for (qsizetype at = 0; at < data.size(); at += size){
            stream.feed(data.mid(at, size));
        }
        stream.finish();
        const QJsonArray content = stream.content();
        check(stream.complete() && !stream.failed(), "the documented stream is read to its end");
        check(stream.stop_reason() == "tool_use", "the stream's stop reason");
        check(text == "Okay, let's check", "the stream's text");
        check(tool == "get_weather", "the stream's tool call is announced");
        check(content.size() == 2, "the stream has two blocks");
        check(
            content[1].toObject().value("input").toObject().value("location").toString() == "San Francisco, CA",
            "the tool call's input is put together from its pieces"
        );
        check(content[1].toObject().value("id").toString() == "toolu_01T1x1fJ34qAmk2tNTrN7Up6", "the tool call's id");
        check(stream.usage().input == 472 && stream.usage().output == 89, "the stream's token counts");
        check(stream.broken_tool_calls().isEmpty(), "no tool call counts as broken");
    }
    {
        MessageStream stream;
        QByteArray data(THINKING_STREAM);
        //  As a server sends it.
        data.replace("\r\n", "\n");
        data.replace("\n", "\r\n");
        for (qsizetype at = 0; at < data.size(); at += 11){
            stream.feed(data.mid(at, 11));
        }
        stream.finish();
        const QJsonArray content = stream.content();
        check(stream.complete() && content.size() == 2, "a stream with a thinking block is read");
        const QJsonObject thinking = content[0].toObject();
        check(thinking.value("type").toString() == "thinking", "the thinking block stays a block");
        check(
            thinking.value("signature").toString() == "EqQBCgIYAhIM1gbcDa9GJwZA2b3hGgxBdjrkzLoky3dl1pkiMOYds",
            "the thinking block's signature is kept as it came"
        );
        check(thinking.value("thinking").isString() && thinking.value("thinking").toString().isEmpty(), "its empty text is kept");
        check(
            stream.usage().cache_read == 900 && stream.usage().cache_write == 50,
            "the tokens read from and written to the cache"
        );
    }
    //  What Claude notes between two tool calls: read as text when the request
    //  asked for it, and kept in its block as it came.
    {
        const auto told = [](QByteArray data, bool asked, QJsonArray& content){
            MessageStream stream;
            stream.notes_in_thinking = asked;
            QString text;
            stream.on_text = [&](const QString& more){
                text += more;
            };
            stream.on_tool = [&](const QString& name){
                text += "[" + name + "]";
            };
            data.replace("\r\n", "\n");
            stream.feed(data);
            stream.finish();
            content = stream.content();
            return text;
        };
        QJsonArray content;
        check(
            told(NOTE_STREAM, true, content) ==
                "The door is locked.\n\nThe clerk spoke of a key. I look for it upstairs.[press]",
            "a note between tool calls is a paragraph of the text, before the call"
        );
        const QJsonObject note = content[2].toObject();
        check(
            content.size() == 4 && note.value("type").toString() == "thinking" &&
            note.value("thinking").toString() == "The clerk spoke of a key. I look for it upstairs." &&
            note.value("signature").toString() == "noted",
            "its block goes back as it came"
        );
        check(told(NOTE_STREAM, false, content) == "The door is locked.[press]", "thinking that was not asked for stays hidden");
        QByteArray cut_off(NOTE_STREAM);
        cut_off.replace("The clerk spoke of a key. ", "This part of the response was interrupted ");
        cut_off.replace("I look for it upstairs.", "before it finished.");
        check(told(cut_off, true, content) == "The door is locked.[press]", "the API's words about an answer that was cut off are no note");
    }
    {
        MessageStream stream;
        stream.feed("event: error\ndata: {\"type\": \"error\", \"error\": {\"type\": \"overloaded_error\", \"message\": \"Overloaded\"}}\n\n");
        stream.finish();
        check(stream.failed() && !stream.complete() && stream.error_type() == "overloaded_error", "an error in the stream");
    }

    //  What a request costs.
    {
        double usd = 0;
        check(estimate_cost("claude-sonnet-5-5", 1000000, 0, 0, 0, usd) && about_equal(usd, 2.0), "the price of Sonnet's input");
        check(
            estimate_cost("claude-sonnet-5-5", 0, 1000000, 1000000, 1000000, usd) && about_equal(usd, 2.5 + 0.10 + 10.0),
            "the prices of Sonnet's cache and output"
        );
        check(estimate_cost("claude-haiku-5-5", 50000, 0, 0, 1000, usd) && about_equal(usd, 0.0055), "the price of Haiku");
        check(
            estimate_cost("claude-haiku-5-5", 150000, 0, 0, 1000, usd) && about_equal(usd, 5 * 0.0155),
            "the price of Haiku for a long request"
        );
        check(estimate_cost("claude-opus-5-5", 0, 0, 1000000, 0, usd) && about_equal(usd, 0.20), "the price of Opus's cache");
        check(!estimate_cost("some-other-model", 1, 1, 1, 1, usd), "a model without a known price");
        check(
            estimate_cost("claude-opus-5-9", 1000000, 0, 0, 0, usd) && about_equal(usd, 4.0) &&
            estimate_cost("claude-newline-7", 1000000, 0, 0, 0, usd) && about_equal(usd, 8.0),
            "a version of Claude that is not known here counts at the price of its line, or at the highest"
        );
        check(
            estimate_cost("claude-haiku-4-5-20251001", 1000000, 0, 0, 1000000, usd) && about_equal(usd, 6.0) &&
            estimate_cost("claude-opus-5", 0, 0, 1000000, 0, usd) && about_equal(usd, 0.5) &&
            estimate_cost("claude-fable-5-1", 0, 1000000, 1000000, 0, usd) && about_equal(usd, 12.75) &&
            estimate_cost("claude-fable-5-2", 1000000, 0, 0, 0, usd) && about_equal(usd, 8.0),
            "an older version of Claude counts at its own price"
        );
        //  The models of Assistant_Models.h: each has a price (for a short
        //  request: Haiku costs more above 100,000 tokens), a hint and a
        //  place in the list, and the defaults are among them.
        bool all_known = true;
        for (const Models::Spec& spec : Models::ALL){
            double each = 0;
            bool listed = false;
            for (const ModelChoice& choice : known_models()){
                listed = listed || choice.id == spec.id;
            }
            all_known = all_known && listed && !model_hint(spec.id).isEmpty() &&
                estimate_cost(spec.id, 1000, 0, 0, 0, each) && about_equal(each * 1000, spec.input);
        }
        check(all_known && known_models().size() == std::size(Models::ALL), "every model has a price, a hint and a place in the list");
        bool defaults_known = true;
        for (const char* id : {Models::CHAT_DEFAULT, Models::PLAY_DEFAULT, Models::WATCH}){
            double each = 0;
            defaults_known = defaults_known && estimate_cost(id, 1, 0, 0, 0, each);
        }
        check(defaults_known && Settings().chat_model == Models::CHAT_DEFAULT, "the default models are known");
        Usage usage;
        usage.input = 12400;
        usage.requests = 1;
        usage.cost_usd = 0.031;
        check(usage_text(usage) == "12.4k tokens, about $0.03", "the text of the meter");
    }

    //  A request's body: what the API documents, and nothing it refuses.
    {
        class NoTransport : public HttpTransport{
        public:
            virtual std::shared_ptr<HttpCall> send(const HttpRequest&, DataHandler, DoneHandler) override{
                return nullptr;
            }
        };
        NoTransport transport;
        ClaudeClient client(transport, []{
            return QString();
        });
        ClaudeRequest request;
        request.model = "claude-sonnet-5-5";
        request.system = "Instructions.";
        request.effort = "low";
        request.messages = QJsonArray{QJsonObject{{"role", "user"}, {"content", "Hello"}}};
        const QJsonObject body = QJsonDocument::fromJson(client.request_body(request)).object();
        check(
            body.value("model").toString() == "claude-sonnet-5-5" && body.value("stream").toBool() &&
            body.value("max_tokens").toInt() > 0 && body.value("system").toString() == "Instructions.",
            "the body of a request"
        );
        check(body.value("cache_control").toObject().value("type").toString() == "ephemeral", "the request asks for caching");
        check(body.value("output_config").toObject().value("effort").toString() == "low", "the request's effort");
        check(
            !body.contains("temperature") && !body.contains("top_p") && !body.contains("top_k") &&
            !body.contains("tool_choice") && !body.contains("tools"),
            "the request has nothing the API refuses"
        );
        check(!body.contains("thinking"), "without tools there are no notes to ask for");
        const auto asks_for_notes = [&](const char* model){
            request.model = model;
            request.tools = QJsonArray{QJsonObject{{"name", "press"}}};
            const QJsonObject thinking =
                QJsonDocument::fromJson(client.request_body(request)).object().value("thinking").toObject();
            return thinking.value("type").toString() == "adaptive" && thinking.value("display").toString() == "updates";
        };
        check(
            asks_for_notes(Models::SONNET) && asks_for_notes(Models::OPUS) && asks_for_notes(Models::FABLE) &&
            asks_for_notes("claude-opus-5-5") && asks_for_notes("claude-fable-5"),
            "with tools the request asks for the notes between them"
        );
        check(
            !asks_for_notes(Models::HAIKU) && !asks_for_notes("claude-sonnet-5") && !asks_for_notes("claude-opus-5"),
            "but not from a model that writes them as text"
        );
    }

    //  An API that does not take the question for the notes: once more without
    //  it, and without it from then on.
    {
        class OldTransport : public HttpTransport{
        public:
            QStringList asked;
            QObject context;
            virtual std::shared_ptr<HttpCall> send(const HttpRequest& request, DataHandler on_data, DoneHandler on_done) override{
                const bool in_body = QJsonDocument::fromJson(request.body).object().contains("thinking");
                const bool in_header = std::any_of(request.headers.begin(), request.headers.end(), [](const HttpHeader& header){
                    return header.name == "anthropic-beta" && header.value.startsWith("thinking-display-updates");
                });
                asked << QString(in_body ? "body" : "-") + (in_header ? "+header" : "");
                QTimer::singleShot(0, &context, [in_body, on_data, on_done]{
                    if (in_body){
                        on_done(json_response(400, QJsonObject{{"type", "error"}, {"error", QJsonObject{
                            {"type", "invalid_request_error"},
                            {"message", "thinking.adaptive.display: Input should be 'omitted' or 'summarized'"},
                        }}}));
                        return;
                    }
                    on_data(make_stream(QJsonArray{QJsonObject{{"type", "text"}, {"text", "Hello."}}}, "end_turn"));
                    HttpResponse response;
                    response.status = 200;
                    on_done(response);
                });
                return std::make_shared<TestCall>();
            }
        };
        OldTransport transport;
        ClaudeClient client(transport, []{
            return QString("sk-ant-test-0123456789");
        });
        client.set_retry_scale(0);
        ClaudeRequest request;
        request.model = Models::SONNET;
        request.tools = QJsonArray{QJsonObject{{"name", "press"}}};
        request.messages = QJsonArray{QJsonObject{{"role", "user"}, {"content", "Hello"}}};
        int answered = 0;
        for (int c = 0; c < 2; c++){
            QEventLoop loop;
            const std::shared_ptr<HttpCall> call = client.send(request, ClaudeEvents(), [&](const ClaudeReply& reply){
                answered += reply.ok ? 1 : 0;
                loop.quit();
            });
            QTimer::singleShot(10000, &loop, &QEventLoop::quit);
            loop.exec();
        }
        check(
            answered == 2 && transport.asked == QStringList({"body+header", "-", "-"}),
            "an API that refuses the question for the notes is asked without it"
        );
    }

    //  A conversation that the API keeps (MessageThread): each request sends
    //  only what is new, and all of it when the API cannot go on.
    {
        //  Keeps conversations by the rules that the API documents.
        class ThreadApi : public HttpTransport{
        public:
            //  What each request was, with the number of messages it sent.
            QStringList asked;
            qsizetype bytes = 0;
            //  A request that the API would not take.
            QString broken_rule;
            //  Of the last answer.
            QJsonArray conversation;
            int looks = 0;                  //  tool calls before the answer in words
            bool knows_threads = true;
            int lost = 0;                   //  as if five minutes went by, this often
            bool cuts_off = false;          //  the connection breaks in the next answer

            virtual std::shared_ptr<HttpCall> send(const HttpRequest& request, DataHandler on_data, DoneHandler on_done) override{
                QByteArray stream;
                const HttpResponse response = answer(request, stream);
                QTimer::singleShot(0, &m_context, [response, stream, on_data, on_done]{
                    if (!stream.isEmpty()){
                        on_data(stream);
                    }
                    on_done(response);
                });
                return std::make_shared<TestCall>();
            }

        private:
            struct Kept{
                QJsonArray messages;
                QJsonObject frame;
                bool continued = false;
            };

            static HttpResponse error(int status, const char* code, const char* message){
                return json_response(status, QJsonObject{{"type", "error"}, {"error", QJsonObject{
                    {"type", status == 404 ? "not_found_error" : "invalid_request_error"}, {"message", message},
                    {"details", QJsonObject{{"error_code", code}}},
                }}});
            }

            HttpResponse answer(const HttpRequest& request, QByteArray& stream){
                bytes += request.body.size();
                QJsonObject frame = QJsonDocument::fromJson(request.body).object();
                QJsonArray messages = frame.take("messages").toArray();
                const QJsonObject thread = frame.take("thread").toObject();
                const QString kind = thread.value("type").toString();
                const bool goes_on = kind == "continue";
                asked << (kind.isEmpty() ? QString("all") : kind) + " " + QString::number(messages.size());

                const bool beta = std::any_of(request.headers.begin(), request.headers.end(), [](const HttpHeader& header){
                    return header.name == "anthropic-beta" && header.value.split(',').contains("message-threads-2026-08-12");
                });
                if (beta == kind.isEmpty()){
                    broken_rule = "the beta header goes with a thread, and only with one";
                }
                if (goes_on == frame.contains("system") || goes_on == frame.contains("tools")){
                    broken_rule = "the instructions and the tools go to the API once";
                }
                if (!kind.isEmpty() && !knows_threads){
                    return error(400, "", "thread: Extra inputs are not permitted");
                }
                frame.remove("system");
                frame.remove("tools");
                if (goes_on){
                    const auto kept = m_kept.find(thread.value("previous_message_id").toString());
                    if (kept == m_kept.end() || lost > 0){
                        lost--;
                        return error(404, "thread_not_found", "The thread was not found.");
                    }
                    if (kept->second.continued){
                        return error(400, "thread_already_continued", "This message was continued already.");
                    }
                    if (kept->second.frame != frame){
                        return error(400, "thread_fingerprint_mismatch", "These fields may not change: model");
                    }
                    kept->second.continued = true;
                    QJsonArray whole = kept->second.messages;
                    for (const QJsonValue& message : std::as_const(messages)){
                        whole.append(message);
                    }
                    messages = whole;
                }

                const QString number = QString::number(++m_answers);
                const QJsonArray content{looks > 0
                    ? QJsonObject{{"type", "tool_use"}, {"id", "toolu_" + number}, {"name", "look"}, {"input", QJsonObject()}}
                    : QJsonObject{{"type", "text"}, {"text", "Done."}}
                };
                stream = make_stream(content, looks > 0 ? "tool_use" : "end_turn");
                stream.replace("\"msg_test\"", "\"msg_" + number.toLatin1() + "\"");
                messages.append(QJsonObject{{"role", "assistant"}, {"content", content}});
                if (!kind.isEmpty()){
                    m_kept["msg_" + number] = Kept{messages, frame, false};
                }
                HttpResponse response;
                if (cuts_off){
                    cuts_off = false;
                    stream.truncate(stream.size() / 2);
                    response.error = "Connection reset";
                    return response;
                }
                looks = std::max(looks - 1, 0);
                conversation = messages;
                response.status = 200;
                return response;
            }

            std::map<QString, Kept> m_kept;
            int m_answers = 0;
            QObject m_context;
        };

        ToolSet tools;
        const QByteArray picture = QByteArray("\xFF\xD8\xFF\xE0", 4) + QByteArray(60000, 'x');
        tools.add(Tool{
            "look", "Shows the screen.", tool_schema({}),
            [](const QJsonObject&){
                return QString("Look");
            },
            [picture](const QJsonObject&, const ToolCallContext&, std::function<void(ToolResult result)> done){
                ToolResult screen = ToolResult::ok("The screen.");
                screen.image = picture;
                done(std::move(screen));
            },
        });

        //  One message of the user, up to Claude's answer in words. Returns what
        //  the requests were, and after which the API has another
        //  conversation than the program.
        const auto turn = [&](ThreadApi& api, Agent& agent, int looks){
            api.asked.clear();
            api.looks = looks;
            QEventLoop loop;
            QString problem = "no end";
            Agent::Events events;
            events.finished = [&](const TurnEnd& end){
                problem = end.message;
                loop.quit();
            };
            agent.set_events(std::move(events));
            QTimer::singleShot(10000, &loop, &QEventLoop::quit);
            agent.ask("Go on.");
            loop.exec();
            agent.set_events(Agent::Events());
            if (!problem.isEmpty()){
                return "failed: " + problem;
            }
            if (!api.broken_rule.isEmpty()){
                return api.broken_rule;
            }
            //  (Another AI than Claude gets the pictures behind the results.)
            return api.conversation == agent.messages() || api.conversation == pictures_after_results(agent.messages())
                ? api.asked.join(", ")
                : QString("another conversation");
        };
        const auto run = [&](ThreadApi& api, const std::function<void(ClaudeClient& client, Agent& agent)>& test){
            ClaudeClient client(api, []{
                return QString("sk-ant-test-0123456789");
            });
            client.set_retry_scale(0);
            Agent agent(client, tools);
            agent.settings().model = Models::SONNET;
            agent.settings().system = "Instructions.";
            test(client, agent);
        };
        const auto check_turn = [&](const QString& asked, const char* expected, const char* what){
            check(asked == expected, (QString(what) + " (" + asked + ")").toLatin1().constData());
        };

        ThreadApi api;
        run(api, [&](ClaudeClient&, Agent& agent){
            //  (A thread that began without a picture does not take one later.)
            check_turn(
                turn(api, agent, 5), "create 1, create 3, continue 1, continue 1, continue 1, continue 1",
                "the API keeps a conversation, and gets only what is new"
            );
            check(api.bytes < 6 * 81000, "each picture goes to the API once");
            check(agent.usage().sent == api.bytes, "what goes to the API is counted");
            check_turn(turn(api, agent, 0), "continue 1", "the next question of the user too");

            api.lost = 1;
            check_turn(
                turn(api, agent, 1), "continue 1, create 15, continue 1",
                "a conversation that the API has lost goes there once more as a whole"
            );
            api.cuts_off = true;
            check_turn(
                turn(api, agent, 0), "continue 1, continue 1, create 19",
                "an answer that broke off on its way is asked for again"
            );
            agent.set_model(Models::OPUS);
            check_turn(turn(api, agent, 0), "create 21", "another model gets the whole conversation");
            agent.settings().effort = "high";
            check_turn(turn(api, agent, 0), "create 23", "so does another effort");

            api.lost = 2;
            check_turn(
                turn(api, agent, 2), "continue 1, create 25, continue 1, all 27, all 29",
                "a conversation that the API cannot keep goes there as a whole each time"
            );
            agent.clear();
            check_turn(turn(api, agent, 0), "create 1", "a new conversation starts anew");
        });

        ThreadApi old;
        old.knows_threads = false;
        run(old, [&](ClaudeClient& client, Agent& agent){
            check_turn(
                turn(old, agent, 1), "create 1, all 1, all 3",
                "an API that keeps no conversations gets them as before"
            );
            OtherModel local;
            local.service = AiService::LOCAL;
            local.base_url = "http://localhost:11434";
            local.model = "qwen3-vl:8b";
            client.set_other_model([local](AiUse){
                return local;
            });
            agent.clear();
            check_turn(turn(old, agent, 1), "all 1, all 3", "a local model is never asked to keep one");
        });
    }

    //  Another AI chosen in the middle of a turn, and back: what one of them
    //  thought does not go to the other, and the conversation goes on.
    {
        class BothTransport : public HttpTransport{
        public:
            virtual std::shared_ptr<HttpCall> send(const HttpRequest& request, DataHandler on_data, DoneHandler on_done) override{
                requests.push_back(request);
                QByteArray stream(requests.size() == 1 ? NOTE_STREAM : THINKING_STREAM);
                stream.replace("\r\n", "\n");
                QTimer::singleShot(0, &m_context, [stream, on_data, on_done]{
                    on_data(stream);
                    HttpResponse response;
                    response.status = 200;
                    on_done(response);
                });
                return std::make_shared<TestCall>();
            }
            std::vector<HttpRequest> requests;
        private:
            QObject m_context;
        };
        BothTransport transport;
        ClaudeClient client(transport, []{
            return QString("sk-ant-test-0123456789");
        });
        OtherModel local;
        client.set_other_model([&local](AiUse){
            return local;
        });
        ToolSet tools;
        tools.add(Tool{
            "press", "Presses a button.", tool_schema({}),
            [](const QJsonObject&){
                return QString("Press");
            },
            [&local](const QJsonObject&, const ToolCallContext&, std::function<void(ToolResult result)> done){
                //  The user switches while the tool runs.
                local.service = AiService::LOCAL;
                local.base_url = "http://localhost:11434";
                local.model = "qwen3-vl:8b";
                done(ToolResult::ok("Pressed."));
            },
        });
        Agent agent(client, tools);
        agent.settings().model = Models::SONNET;
        const auto ask = [&](const char* text){
            QEventLoop loop;
            QString problem = "no end";
            Agent::Events events;
            events.finished = [&](const TurnEnd& end){
                problem = end.message;
                loop.quit();
            };
            agent.set_events(std::move(events));
            QTimer::singleShot(10000, &loop, &QEventLoop::quit);
            agent.ask(text);
            loop.exec();
            agent.set_events(Agent::Events());
            return problem.isEmpty();
        };
        //  Where a request went, how many messages it had, and "+thinking" with
        //  a thinking block in one of them.
        const auto sent = [&](size_t index){
            if (index >= transport.requests.size()){
                return QString("nothing");
            }
            const HttpRequest& request = transport.requests[index];
            const QJsonObject body = QJsonDocument::fromJson(request.body).object();
            const QJsonArray messages = body.value("messages").toArray();
            bool thinking = false;
            for (const QJsonValue& message : messages){
                for (const QJsonValue& block : message.toObject().value("content").toArray()){
                    thinking = thinking || block.toObject().value("type").toString() == "thinking";
                }
            }
            return request.url.host() + " " + body.value("thread").toObject().value("type").toString() + " " +
                QString::number(messages.size()) + (thinking ? " +thinking" : "");
        };
        check(ask("Open the door."), "a turn in which another AI is chosen comes to its end");
        check(
            transport.requests.size() == 2 && sent(0) == "api.anthropic.com create 1" && sent(1) == "localhost  3",
            ("the local model goes on without what Claude thought (" + sent(1) + ")").toLatin1().constData()
        );
        check(ask("And now?") && sent(2) == "localhost  5 +thinking", "its own thinking goes back to it");
        local = OtherModel();
        check(
            ask("Go on.") && sent(3) == "api.anthropic.com create 7",
            ("Claude goes on without what the local model thought (" + sent(3) + ")").toLatin1().constData()
        );
        agent.set_model(Models::OPUS);
        agent.set_model(Models::SONNET);
        check(
            ask("Go on.") && sent(4) == "api.anthropic.com continue 1",
            "a model that was only looked at changes nothing"
        );
    }

    //  The workspace of the API: named for a key that was not made for one,
    //  and words for the user when the API misses it.
    {
        class NoTransport : public HttpTransport{
        public:
            virtual std::shared_ptr<HttpCall> send(const HttpRequest&, DataHandler, DoneHandler) override{
                return nullptr;
            }
        };
        //  A header's value, "(none)" or "(twice)".
        const auto header_of = [](const std::vector<HttpHeader>& headers, const char* name){
            QByteArray value = "(none)";
            int found = 0;
            for (const HttpHeader& header : headers){
                if (header.name == name){
                    value = header.value;
                    found++;
                }
            }
            return found > 1 ? QByteArray("(twice)") : value;
        };
        NoTransport transport;
        QString workspace_id;
        ClaudeClient client(
            transport,
            []{
                return QString("  sk-ant-test-0123456789\n");
            },
            [&workspace_id]{
                return workspace_id;
            }
        );
        std::vector<HttpHeader> headers = client.request_headers();
        check(
            header_of(headers, "x-api-key") == "sk-ant-test-0123456789" &&
            header_of(headers, "anthropic-version").startsWith("20") &&
            header_of(headers, "content-type") == "application/json",
            "the headers of a request"
        );
        check(header_of(headers, "anthropic-workspace-id") == "(none)", "no workspace is named unless one is set");
        workspace_id = " wrkspc_01JwQvzr7rXLA5AGx3HKfFUJ ";
        headers = client.request_headers();
        check(
            header_of(headers, "anthropic-workspace-id") == "wrkspc_01JwQvzr7rXLA5AGx3HKfFUJ",
            "the workspace that is set is named"
        );

        const QString unscoped =
            "This API key is not scoped to a workspace, so this request must include the anthropic-workspace-id "
            "header with the ID of the workspace to use. Add the header, or use an API key that is scoped to a "
            "workspace.";
        const QString told = api_error_text("invalid_request_error", 400, unscoped, QString(), false);
        check(
            told.contains("was not made for one workspace") && told.contains("settings of this panel") &&
            told.contains(unscoped),
            "a key without a workspace: what to do about it"
        );
        check(
            api_error_text(
                "invalid_request_error", 400, "anthropic-workspace-id header must be a valid workspace ID.",
                QString(), true
            ).contains("did not take the workspace ID"),
            "a workspace ID the API does not take"
        );
        check(
            api_error_text("not_found_error", 404, "Not found", QString(), true).contains("workspace ID") &&
            !api_error_text("not_found_error", 404, "model: claude-none", QString(), false).contains("workspace"),
            "the workspace ID is pointed at only when one was named"
        );
        check(
            clean_workspace_id("  wrkspc_01Ab-Z9\r\nx-other: y ") == "wrkspc_01Ab-Z9x-othery" &&
            clean_workspace_id(QString()).isEmpty(),
            "a workspace ID is letters, digits, _ and - alone"
        );
    }

    //  A local model instead of Claude: its address, the request as it goes
    //  there, what it costs, and words for the user when it fails.
    {
        check(
            normalize_local_url("localhost:11434") == "http://localhost:11434" &&
            normalize_local_url(" http://127.0.0.1:1234/v1/ ") == "http://127.0.0.1:1234" &&
            normalize_local_url("http://pc.local:8080/v1/messages") == "http://pc.local:8080" &&
            normalize_local_url("https://models.example/api") == "https://models.example/api" &&
            normalize_local_url("http://user:secret@localhost:11434?x=1") == "http://localhost:11434" &&
            normalize_local_url(QString()).isEmpty() && normalize_local_url("ftp://localhost").isEmpty(),
            "a local model's address as it is used"
        );
        check(
            normalize_local_url("models.example/api/v1") == "https://models.example/api" &&
            normalize_local_url("192.168.1.20:11434") == "http://192.168.1.20:11434" &&
            normalize_local_url("gaming-pc:1234") == "http://gaming-pc:1234" &&
            normalize_local_url("8.8.8.8:80") == "https://8.8.8.8:80" &&
            normalize_local_url("http://models.example") == "http://models.example",
            "without http:// or https:// in front: https for an address on the internet"
        );
        bool own = true;
        for (const char* address : {
            "http://localhost:11434", "http://127.0.0.1:1234", "http://[::1]:8080", "http://10.0.0.5", "http://172.20.1.1:80",
            "http://192.168.178.30:11434", "http://169.254.3.4", "http://100.101.102.103:11434", "http://[fd00::12]:11434",
            "http://gaming-pc:11434", "http://PC.local:8080", "http://pc.fritz.box", "http://0.0.0.0:11434", "http://[::]:8080",
        }){
            own = own && on_own_network(address);
        }
        check(own, "an address of the user's own network");
        bool elsewhere = true;
        for (const char* address : {
            "https://openrouter.ai/api", "http://172.32.0.1", "http://100.128.0.1", "http://192.169.0.1", "https://8.8.8.8",
            "https://localhost.example.com", "https://192.168.1.1.example.com", "https://local", "",
        }){
            elsewhere = elsewhere && (QByteArray(address) == "https://local") == on_own_network(address);
        }
        check(elsewhere, "an address on the internet, also one that looks like the user's own");
        const auto price = [](const char* address, double input_usd, double output_usd){
            OtherModel model;
            model.service = AiService::LOCAL;
            model.base_url = address;
            model.model = "m";
            model.input_usd = input_usd;
            model.output_usd = output_usd;
            return model.price();
        };
        using Price = OtherModel::Price;
        check(
            price("http://localhost:11434", -1, -1) == Price::FREE && price("https://models.example", -1, -1) == Price::UNKNOWN &&
            price("https://models.example", 0, 0) == Price::FREE && price("https://models.example", 0.1, 0.5) == Price::KNOWN &&
            price("https://models.example", 0.1, -1) == Price::UNKNOWN && price("https://models.example", 0, -1) == Price::UNKNOWN &&
            price("http://localhost:4000", 0.1, 0.5) == Price::KNOWN && price("http://localhost:4000", -1, 0.5) == Price::UNKNOWN,
            "a model on the internet is only free when the user says so"
        );
        class LocalTransport : public HttpTransport{
        public:
            virtual std::shared_ptr<HttpCall> send(const HttpRequest& request, DataHandler on_data, DoneHandler on_done) override{
                requests.push_back(request);
                std::shared_ptr<TestCall> call = std::make_shared<TestCall>();
                QByteArray stream(DOCUMENTED_STREAM);
                stream.replace("\r\n", "\n");
                HttpResponse response;
                response.status = 200;
                if (!errors.empty()){
                    response.status = errors.front().first;
                    response.body = errors.front().second;
                    errors.erase(errors.begin());
                    stream.clear();
                }
                QTimer::singleShot(0, &m_context, [call, stream, response, on_data, on_done]{
                    if (call->aborted){
                        return;
                    }
                    if (on_data && !stream.isEmpty()){
                        on_data(stream);
                    }
                    if (on_done){
                        on_done(response);
                    }
                });
                return call;
            }
            std::vector<HttpRequest> requests;
            //  What the next requests get instead of an answer.
            std::vector<std::pair<int, QByteArray>> errors;
        private:
            QObject m_context;
        };
        LocalTransport transport;
        ClaudeClient client(transport, []{
            return QString("sk-ant-not-for-the-local-model");
        });
        bool budget_asked = false;
        double spent = 0;
        client.set_spending(
            [&budget_asked]{
                budget_asked = true;
                return QString("Over the limit.");
            },
            [&spent](const Usage& used){
                spent += used.cost_usd;
            }
        );
        OtherModel local;
        local.service = AiService::LOCAL;
        local.base_url = "localhost:11434/v1";
        local.model = " qwen3-vl:8b ";
        client.set_other_model([&local](AiUse){
            return local;
        });
        ClaudeRequest request;
        request.model = "claude-sonnet-5-5";
        request.effort = "low";
        request.messages = QJsonArray{QJsonObject{{"role", "user"}, {"content", "Hello"}}};
        const QJsonObject body = QJsonDocument::fromJson(client.request_body(request)).object();
        check(
            body.value("model").toString() == "qwen3-vl:8b" && body.value("stream").toBool() &&
            !body.contains("cache_control") && !body.contains("output_config"),
            "a request for a local model: its model, without caching or effort"
        );
        QEventLoop loop;
        bool done = false;
        ClaudeReply reply;
        std::shared_ptr<HttpCall> call = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
            reply = answer;
            done = true;
            loop.quit();
        });
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        if (!done){
            loop.exec();
        }
        bool key_kept_home = true;
        QByteArray sent_key;
        if (!transport.requests.empty()){
            for (const HttpHeader& header : transport.requests[0].headers){
                key_kept_home = key_kept_home && !header.value.contains("sk-ant-");
                if (header.name == "x-api-key"){
                    sent_key = header.value;
                }
            }
        }
        check(
            done && reply.ok && transport.requests.size() == 1 &&
            transport.requests[0].url.toString() == "http://localhost:11434/v1/messages",
            "a local model is asked at its own address"
        );
        check(key_kept_home && !sent_key.isEmpty(), "the Claude API key never goes to a local model");
        check(
            !budget_asked && spent == 0 && reply.usage.cost_known && reply.usage.cost_usd == 0 && reply.usage.requests == 1,
            "a local model costs nothing and is not held to the cost limits"
        );
        {
            //  At an address on the internet: with its price it counts, and is
            //  held to the limits.
            OtherModel paid = local;
            paid.base_url = "models.example/api";
            paid.input_usd = 0.5;
            paid.output_usd = 2;
            client.set_other_model([&paid](AiUse){
                return paid;
            });
            QString refusal;
            int counted = 0;
            client.set_spending(
                [&]{
                    return refusal;
                },
                [&](const Usage& used){
                    counted++;
                    spent += used.cost_usd;
                }
            );
            const auto ask = [&]{
                QEventLoop wait;
                ClaudeReply answered;
                const std::shared_ptr<HttpCall> asked = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                    answered = answer;
                    wait.quit();
                });
                QTimer::singleShot(10000, &wait, &QEventLoop::quit);
                wait.exec();
                return answered;
            };
            const ClaudeReply priced = ask();
            const double expected = ((double)priced.usage.prompt() * 0.5 + (double)priced.usage.output * 2) / 1000000;
            check(
                priced.ok && transport.requests.back().url.toString() == "https://models.example/api/v1/messages" &&
                expected > 0 && priced.usage.cost_known && about_equal(priced.usage.cost_usd, expected) &&
                counted == 1 && about_equal(spent, expected),
                "a model on the internet counts at the price that is filled in"
            );
            paid.output_usd = -1;
            const ClaudeReply unpriced = ask();
            check(
                unpriced.ok && !unpriced.usage.cost_known && unpriced.usage.cost_usd == 0 && counted == 2,
                "without its price its cost is not known: it does not pass for free"
            );
            refusal = "Over the limit.";
            const size_t before = transport.requests.size();
            check(
                ask().error_type == "budget" && transport.requests.size() == before,
                "over the limit nothing goes to it"
            );
            client.set_other_model([&local](AiUse){
                return local;
            });
        }
        {
            //  What a local server refuses says nothing about Claude's API, and
            //  a request that is tried again goes to where it went before.
            client.set_spending(nullptr, nullptr);
            client.set_retry_scale(0);
            const auto ask = [&](const std::function<void()>& meanwhile){
                QEventLoop wait;
                ClaudeReply answered;
                const std::shared_ptr<HttpCall> asked = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                    answered = answer;
                    wait.quit();
                });
                if (meanwhile){
                    meanwhile();
                }
                QTimer::singleShot(10000, &wait, &QEventLoop::quit);
                wait.exec();
                return answered;
            };
            const char* const REFUSED =
                R"({"type":"error","error":{"type":"invalid_request_error","message":"output_config.effort, cache_control: unknown"}})";
            transport.errors = {{400, REFUSED}};
            const bool refused = !ask(nullptr).ok;
            const OtherModel kept = local;
            transport.errors = {{529, R"({"type":"error","error":{"type":"overloaded_error","message":"Busy"}})"}};
            transport.requests.clear();
            const bool tried_again = ask([&local]{ local = OtherModel(); }).ok;
            check(
                tried_again && transport.requests.size() == 2 &&
                transport.requests[0].url == transport.requests[1].url && transport.requests[1].url.host() == "localhost" &&
                transport.requests[0].body == transport.requests[1].body,
                "a request stays with the AI that it was for when it is tried again"
            );
            ask(nullptr);
            const QJsonObject to_claude = QJsonDocument::fromJson(transport.requests.back().body).object();
            check(
                refused && transport.requests.back().url.host() == "api.anthropic.com" &&
                to_claude.contains("output_config") && to_claude.contains("cache_control"),
                "what a local server does not take is still sent to Claude"
            );
            local = kept;
        }
        {
            local.model.clear();
            const size_t before = transport.requests.size();
            QEventLoop wait;
            ClaudeReply refused;
            const std::shared_ptr<HttpCall> asked = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                refused = answer;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            check(
                !refused.ok && refused.error_type == "no_key" && transport.requests.size() == before,
                "without a model's name nothing is asked: Claude does not take its place"
            );
        }
        check(
            local_error_text("network", 0, "Connection refused", "http://localhost:11434").contains("Is the server running") &&
            local_error_text("api_error", 400, "registry.ollama.ai/library/gemma2:2b does not support tools", "x").contains("cannot use tools") &&
            local_error_text("not_found_error", 404, "model 'x' not found", "x").contains("does not know this model"),
            "words for the user when a local model fails"
        );
    }

    //  OpenRouter: its list, a request as it goes there, what it costs, words
    //  for the user when it fails, and signing in.
    {
        const std::vector<ModelChoice> models = read_openrouter_models(OPENROUTER_MODELS);
        QStringList ids;
        for (const ModelChoice& model : models){
            ids.append(model.id);
        }
        check(
            ids == QStringList({"anthropic/claude-sonnet-5.6", "google/gemini-test", "maker/blind:free", "openai/gpt-6.2-sol"}),
            ("OpenRouter's models that fit here, by name: " + ids.join(' ')).toLatin1().constData()
        );
        if (models.size() == 4){
            const ModelFacts& gpt = models[3].facts;
            check(
                models[3].name == "OpenAI: GPT-6.2 Sol" && about_equal(gpt.input_usd, 2) && about_equal(gpt.output_usd, 10) &&
                about_equal(gpt.cache_read_usd, 0.1) && gpt.cache_write_usd < 0 && gpt.context == 400000 &&
                gpt.max_output == 128000 && gpt.pictures && gpt.effort,
                "what OpenRouter's list says of a model"
            );
            check(!models[1].facts.effort && models[1].facts.max_output == 0, "and what it does not say");
            check(!models[2].facts.pictures && models[2].facts.input_usd == 0, "a free model that sees no pictures");
        }
        check(read_openrouter_models("<html>").empty() && read_openrouter_models("{}").empty(), "no list, no models");

        ScriptedTransport transport;
        transport.stream = DOCUMENTED_STREAM;
        transport.stream.replace("\r\n", "\n");
        ClaudeClient client(transport, []{
            return QString("sk-ant-not-for-openrouter");
        });
        client.set_retry_scale(0);
        double spent = 0;
        QString refusal;
        client.set_spending(
            [&]{
                return refusal;
            },
            [&](const Usage& used){
                spent += used.cost_usd;
            }
        );
        //  The chat asks Claude, what plays asks GPT.
        OtherModel gpt;
        gpt.service = AiService::OPENROUTER;
        gpt.base_url = OPENROUTER_URL;
        gpt.model = "openai/gpt-6.2-sol";
        gpt.name = "OpenAI: GPT-6.2 Sol";
        gpt.key = " sk-or-test\n";
        gpt.input_usd = 2;
        gpt.output_usd = 10;
        gpt.max_output = 8000;
        gpt.effort = true;
        client.set_other_model([&gpt](AiUse use){
            return use == AiUse::PLAY ? gpt : OtherModel();
        });

        const QJsonObject picture{{"type", "image"}, {"source", QJsonObject{{"type", "base64"}, {"data", "AAAA"}}}};
        const auto result_of = [](const char* id, const QJsonArray& content){
            return QJsonObject{{"type", "tool_result"}, {"tool_use_id", id}, {"content", content}};
        };
        const auto text_of = [](const char* text){
            return QJsonObject{{"type", "text"}, {"text", text}};
        };
        ClaudeRequest request;
        request.model = "claude-sonnet-5-6";
        request.max_tokens = 32000;
        request.effort = "low";
        request.system = "You play.";
        request.use = AiUse::PLAY;
        request.thread = std::make_shared<MessageThread>();
        request.messages = QJsonArray{
            QJsonObject{{"role", "user"}, {"content", "Play."}},
            QJsonObject{{"role", "assistant"}, {"content", QJsonArray{
                QJsonObject{{"type", "thinking"}, {"thinking", "Hm."}, {"signature", "x"}},
                QJsonObject{{"type", "tool_use"}, {"id", "a"}, {"name", "look"}, {"input", QJsonObject()}},
                QJsonObject{{"type", "tool_use"}, {"id", "b"}, {"name", "look"}, {"input", QJsonObject()}},
            }}},
            QJsonObject{{"role", "user"}, {"content", QJsonArray{
                result_of("a", QJsonArray{text_of("Seen."), picture}), result_of("b", QJsonArray{text_of("Too.")}),
                text_of("Go on."),
            }}},
        };
        const auto ask = [&]{
            QEventLoop wait;
            ClaudeReply answered;
            answered.error_message = "no answer";
            const std::shared_ptr<HttpCall> asked = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                answered = answer;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            return answered;
        };
        const auto body_of = [](const HttpRequest& sent){
            return QJsonDocument::fromJson(sent.body).object();
        };
        const auto last_types = [&](const HttpRequest& sent){
            QStringList types;
            for (const QJsonValue& block : body_of(sent).value("messages").toArray().last().toObject().value("content").toArray()){
                types.append(block.toObject().value("type").toString());
            }
            return types.join(' ');
        };

        ClaudeReply reply = ask();
        check(
            reply.ok && transport.requests.size() == 1 &&
            transport.requests[0].url.toString() == "https://openrouter.ai/api/v1/messages",
            ("OpenRouter is asked at its own address: " + reply.error_message).toLatin1().constData()
        );
        if (!transport.requests.empty()){
            const HttpRequest& sent = transport.requests[0];
            QStringList names;
            bool bearer = false;
            for (const HttpHeader& header : sent.headers){
                names.append(QString::fromLatin1(header.name));
                bearer = bearer || (header.name == "authorization" && header.value == "Bearer sk-or-test");
            }
            check(
                bearer && names.size() == 3 && names.contains("anthropic-version") && names.contains("content-type"),
                "OpenRouter gets its own key, and nothing that names the program or the user"
            );
            const QJsonObject body = body_of(sent);
            check(
                body.value("model").toString() == "openai/gpt-6.2-sol" && body.value("max_tokens").toInt() == 8000 &&
                body.value("output_config").toObject().value("effort").toString() == "low" &&
                !body.contains("cache_control") && !body.contains("thread") && !body.contains("thinking"),
                "a request for a model at OpenRouter: no more than that model gives, and nothing that is only Claude's"
            );
            check(
                last_types(sent) == "tool_result tool_result text image text",
                ("a picture comes behind the results of the tools: " + last_types(sent)).toLatin1().constData()
            );
            check(
                has_no_picture_inside(body.value("messages").toArray()),
                "and is no longer inside a result"
            );
        }
        const double at_price = (472.0 * 2 + 89.0 * 10) / 1000000;
        check(
            reply.usage.cost_known && about_equal(reply.usage.cost_usd, at_price) && about_equal(spent, at_price),
            "what it cost, at the prices of OpenRouter's list"
        );
        spent = 0;
        transport.stream.replace("\"usage\":{\"output_tokens\":89}", "\"usage\":{\"output_tokens\":89,\"cost\":0.0123}");
        reply = ask();
        check(
            reply.ok && about_equal(reply.usage.cost_usd, 0.0123) && about_equal(spent, 0.0123),
            "what it cost, as OpenRouter says it"
        );

        request.use = AiUse::CHAT;
        request.thread.reset();
        reply = ask();
        check(
            reply.ok && transport.requests.back().url.host() == "api.anthropic.com" &&
            last_types(transport.requests.back()) == "tool_result tool_result text",
            "the chat still asks Claude, with the picture where it was"
        );
        request.use = AiUse::PLAY;

        //  Claude at OpenRouter takes what Claude takes.
        const OtherModel before = gpt;
        gpt.model = "anthropic/claude-sonnet-5.6";
        reply = ask();
        check(
            reply.ok && body_of(transport.requests.back()).contains("cache_control") &&
            last_types(transport.requests.back()) == "tool_result tool_result text",
            "Claude at OpenRouter is told to cache, and gets its pictures as results"
        );
        gpt = before;

        //  What a model does not take is left out, for that model alone.
        transport.errors = {{400, R"({"type":"error","error":{"type":"invalid_request_error","message":"output_config.effort is not supported"}})"}};
        reply = ask();
        const bool without_effort = !body_of(transport.requests.back()).contains("output_config");
        gpt.model = "openai/gpt-6-luna";
        ask();
        check(
            reply.ok && without_effort && body_of(transport.requests.back()).contains("output_config"),
            "an effort that one model does not take is still sent to another"
        );
        gpt = before;
        transport.errors = {{400, R"({"error":{"message":"Invalid signature in thinking block","code":400}})"}};
        reply = ask();
        check(
            reply.ok && !transport.requests.back().body.contains("\"thinking\"") && !transport.requests.back().body.contains("Hm."),
            "thinking that a model does not take back is left out"
        );

        //  No credit, no key, over the limit: never Claude instead.
        transport.errors = {{402, R"({"error":{"message":"Insufficient credits","code":402}})"}};
        size_t asked = transport.requests.size();
        reply = ask();
        check(
            !reply.ok && transport.requests.size() == asked + 1 && reply.error_message.contains("credit at OpenRouter"),
            "without credit it is not asked again, and the user is told"
        );
        asked = transport.requests.size();
        gpt.key.clear();
        reply = ask();
        check(
            !reply.ok && reply.error_type == "no_key" && reply.error_message.contains("OpenRouter") && transport.requests.size() == asked,
            "without a key of OpenRouter nothing is asked, also not Claude"
        );
        gpt = before;
        refusal = "Over the limit.";
        check(ask().error_type == "budget" && transport.requests.size() == asked, "over the cost limit nothing goes to OpenRouter");
        gpt.input_usd = 0;
        gpt.output_usd = 0;
        check(ask().ok, "a free model is not held to the cost limits");
        check(ask().error_type == "budget", "until OpenRouter says that an answer of it cost something");
        gpt = before;
        refusal.clear();

        //  A short answer leaves room to think, and the answer fits with what is asked.
        request.max_tokens = 200;
        ask();
        const int room = body_of(transport.requests.back()).value("max_tokens").toInt();
        gpt.context = 8192;
        ask();
        check(
            room == 4096 && body_of(transport.requests.back()).value("max_tokens").toInt() == 2048,
            "a model that thinks has room for its answer, and no more than it can take"
        );
        gpt = before;

        //  Nobody waits for the rest: what came in counts all the same.
        {
            spent = 0;
            std::shared_ptr<HttpCall> stopped;
            QEventLoop wait;
            ClaudeEvents events;
            events.text = [&](const QString&){
                stopped->abort();
                QTimer::singleShot(50, &wait, &QEventLoop::quit);
            };
            bool answered = false;
            stopped = client.send(request, events, [&](const ClaudeReply&){
                answered = true;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            check(
                !answered && spent >= 472.0 * 2 / 1000000 && spent < at_price,
                "an answer that is stopped halfway counts for what came in"
            );
        }

        //  A model that sees no pictures.
        gpt.pictures = false;
        asked = transport.requests.size();
        reply = ask();
        check(
            !reply.ok && reply.error_message.contains("does not see pictures") && transport.requests.size() == asked,
            "what plays does not go on with a model that sees nothing"
        );
        request.use = AiUse::CHAT;
        request.ask = std::make_shared<const OtherModel>(gpt);
        reply = ask();
        check(
            reply.ok && !transport.requests.back().body.contains("\"image\"") &&
            transport.requests.back().body.contains("A picture that you cannot see"),
            "a conversation with pictures goes on with such a model, without them"
        );
        request.use = AiUse::PLAY;
        request.ask.reset();
        gpt = before;

        {
            MessageStream stream;
            stream.feed(
                "data: {\"type\":\"content_block_start\",\"index\":0,\"content_block\":{\"type\":\"tool_use\",\"id\":\"functions.look:0\",\"name\":\"look\",\"input\":{}}}\n\n"
                "data: {\"type\":\"content_block_stop\",\"index\":0}\n\n"
                "data: {\"type\":\"error\",\"error\":{\"code\":429,\"message\":\"Slow down\"}}\n\n"
            );
            stream.finish();
            check(
                stream.content().at(0).toObject().value("id").toString() == "functions_look_0" &&
                stream.failed() && stream.error_status() == 429,
                "a call of another AI has a name that Claude takes, and an error halfway has its number"
            );
        }

        check(
            openrouter_error_text("", 401, "User not found.").contains("did not accept the key") &&
            openrouter_error_text("", 404, "No endpoints found that support tool use.").contains("cannot use tools") &&
            openrouter_error_text("", 404, "No endpoints found that support image input").contains("cannot see pictures") &&
            openrouter_error_text("", 404, "No endpoints found matching your data policy").contains("privacy settings") &&
            openrouter_error_text("", 429, "Rate limit exceeded: free-models-per-day").contains("tomorrow") &&
            openrouter_error_text("", 429, "Rate limit exceeded").contains("slow down") &&
            openrouter_error_text("network", 0, "Host not found").contains("No answer from OpenRouter"),
            "words for the user when OpenRouter fails"
        );

        //  (The example of RFC 7636, appendix B.)
        check(
            BrowserLogin::challenge_of("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") ==
            "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM",
            "what goes along with the sign-in, as PKCE wants it"
        );
        const auto brought = [](const char* line) -> QString{
            QUrlQuery fields;
            return BrowserLogin::read_request(line, "/sign/in", fields)
                ? field_of(fields, "code") + "/" + field_of(fields, "error") : QString("no");
        };
        check(
            brought("GET /sign/in?code=a%2Bcode HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n") == "a+code/" &&
            brought("GET /sign/in?error=access_denied HTTP/1.1\r\n\r\n") == "/access_denied" &&
            brought("GET /sign/other?code=a HTTP/1.1\r\n\r\n") == "no" && brought("GET /favicon.ico HTTP/1.1\r\n\r\n") == "no" &&
            brought("POST /sign/in?code=a HTTP/1.1\r\n\r\n") == "no" && brought("") == "no",
            "the code of the browser is taken from its own page alone"
        );
    }

    //  OpenAI: its models, a request as its API wants it, an answer as it streams
    //  in, what goes back to it, what it costs, and what goes wrong.
    {
        QStringList ids;
        const OpenAiList has = read_openai_models(OPENAI_MODELS);
        for (const ModelChoice& model : has.models){
            ids.append(model.id + "=" + model.name);
        }
        check(
            ids == QStringList({
                "gpt-6-luna=GPT-6 Luna", "gpt-6.1-terra=GPT-6.1 Terra", "gpt-6.2-sol=GPT-6.2 Sol", "gpt-6.5-sol=GPT-6.5 Sol",
            }),
            ("OpenAI's models that fit here, and the newest one of a line: " + ids.join(' ')).toLatin1().constData()
        );
        const OpenAiList none = read_openai_models("<html>");
        const OpenAiList older = read_openai_models(R"json({"data":[{"id":"gpt-5.4-mini"},{"id":"gpt-image-3"}]})json");
        check(
            none.models.empty() && none.ids.isEmpty() && !none.lacks("gpt-6-luna") && has.ids.size() == 11 &&
            has.lacks("gpt-6.3-astra") && !has.lacks("gpt-5.4") &&
            older.models.size() == 1 && older.models[0].name == "GPT-5.4 Mini",
            "what a key can use, and what is known of it without a list"
        );
        bool each = !openai_models().empty();
        for (const ModelChoice& model : openai_models()){
            each = each && model.facts.counted_like.isEmpty() && model.facts.pictures && model.facts.effort &&
                model.facts.input_usd > 0 && model.facts.cache_read_usd < model.facts.input_usd &&
                model.facts.cache_write_usd > model.facts.input_usd && openai_model(model.id).name == model.name;
        }
        check(
            each && openai_model(Models::OPENAI_DEFAULT).facts.counted_like.isEmpty(),
            "each model of OpenAI that is offered has its price"
        );
        const auto costs = [](const char* id, double input, double output, const char* like, const char* name){
            const ModelChoice model = openai_model(id);
            return
                about_equal(model.facts.input_usd, input) && about_equal(model.facts.output_usd, output) &&
                model.facts.counted_like == like && model.name == name;
        };
        check(
            costs("gpt-6-luna-2026-10-06", 0.1, 0.5, "", "gpt-6-luna-2026-10-06") &&
            costs("gpt-5.6-sol", 5, 30, "", "GPT-5.6 Sol") && costs("gpt-5.4-2026-03-05", 2.5, 15, "", "gpt-5.4-2026-03-05"),
            "an older model of OpenAI counts at its own price, not at that of the newest one"
        );
        check(
            costs("gpt-7-luna", 0.1, 0.5, "GPT-6 Luna", "GPT-7 Luna") &&
            costs("gpt-5-sol", 30, 180, "GPT-5.5 Pro", "GPT-5 Sol") &&
            costs("gpt-6.2-sol-pro", 30, 180, "GPT-5.5 Pro", "gpt-6.2-sol-pro") &&
            costs("o9-something-new", 30, 180, "GPT-5.5 Pro", "o9-something-new") &&
            model_facts_text(openai_model("gpt-7-luna").facts).contains("counted like GPT-6 Luna"),
            "one that is not known counts like the one before it, or like the most expensive one"
        );
        check(
            is_openai_model_id("gpt-6.2-sol") && is_openai_model_id("GPT-6-Luna-2026-10-06") && is_openai_model_id("o4-mini") &&
            is_openai_model_id("ft:gpt-5.4:me::x1") && !is_openai_model_id("sk-proj-a-b-c") && !is_openai_model_id("") &&
            !is_openai_model_id("gpt 6 luna") && !is_openai_model_id("text-embedding-3-large"),
            "a key that is pasted for a model is not taken for one"
        );

        OtherModel gpt;
        static_cast<ModelFacts&>(gpt) = openai_model("gpt-6.2-sol").facts;
        gpt.service = AiService::OPENAI;
        gpt.base_url = OPENAI_URL;
        gpt.model = "gpt-6.2-sol";
        gpt.name = "GPT-6.2 Sol";
        gpt.key = " sk-proj-test\n";
        {
            Usage used;
            used.input = 72000;
            used.cache_read = 200000;
            used.output = 1000;
            const double normal = gpt.cost(used);
            used.input++;
            check(
                about_equal(normal, 0.144 + 0.02 + 0.01) && about_equal(gpt.cost(used), 2 * (0.144002 + 0.02) + 0.015),
                "a very long request to OpenAI costs more"
            );
        }

        ScriptedTransport transport;
        const QJsonArray said{
            QJsonObject{{"type", "text"}, {"text", "The door is locked, so I look for the key first."}},
            QJsonObject{{"type", "tool_use"}, {"id", "call_1"}, {"name", "look"}, {"input", QJsonObject{{"area", "whole screen"}}}},
        };
        transport.stream = make_openai_stream(said);
        ClaudeClient client(transport, []{
            return QString("sk-ant-not-for-openai");
        });
        client.set_retry_scale(0);
        double spent = 0;
        client.set_spending(nullptr, [&](const Usage& used){
            spent += used.cost_usd;
        });
        client.set_other_model([&gpt](AiUse){
            return gpt;
        });
        const QJsonObject picture{
            {"type", "image"}, {"source", QJsonObject{{"type", "base64"}, {"media_type", "image/jpeg"}, {"data", "AAAA"}}},
        };
        const auto text_of = [](const char* text){
            return QJsonObject{{"type", "text"}, {"text", text}};
        };
        ClaudeRequest request;
        request.model = "claude-sonnet-5-6";
        request.max_tokens = 32000;
        request.effort = "low";
        request.system = "You play.";
        request.use = AiUse::PLAY;
        request.thread = std::make_shared<MessageThread>();
        request.tools = QJsonArray{QJsonObject{
            {"name", "look"}, {"description", "Looks."}, {"input_schema", QJsonObject{{"type", "object"}}},
        }};
        const QJsonArray start{
            QJsonObject{{"role", "user"}, {"content", "Play."}},
            QJsonObject{{"role", "assistant"}, {"content", QJsonArray{
                QJsonObject{{"type", "thinking"}, {"thinking", "Hm."}, {"signature", "of-claude"}},
                text_of("I look."),
                QJsonObject{{"type", "tool_use"}, {"id", "a"}, {"name", "look"}, {"input", QJsonObject()}},
                QJsonObject{{"type", "tool_use"}, {"id", "b"}, {"name", "look"}, {"input", QJsonObject{{"x", 1}}}},
            }}},
            QJsonObject{{"role", "user"}, {"content", QJsonArray{
                QJsonObject{{"type", "tool_result"}, {"tool_use_id", "a"}, {"content", QJsonArray{text_of("Seen."), picture}}},
                QJsonObject{{"type", "tool_result"}, {"tool_use_id", "b"}, {"content", "No."}, {"is_error", true}},
                text_of("Go on."), picture,
            }}},
        };
        request.messages = start;
        QString text_shown;
        QStringList tools_shown;
        const auto ask = [&]{
            text_shown.clear();
            tools_shown.clear();
            ClaudeEvents events;
            events.text = [&](const QString& text){
                text_shown += text;
            };
            events.restart = [&]{
                text_shown.clear();
            };
            events.tool = [&](const QString& name){
                tools_shown.append(name);
            };
            QEventLoop wait;
            ClaudeReply answered;
            answered.error_message = "no answer";
            const std::shared_ptr<HttpCall> asked = client.send(request, events, [&](const ClaudeReply& answer){
                answered = answer;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            return answered;
        };
        const auto body_sent = [&]{
            return QJsonDocument::fromJson(transport.requests.back().body).object();
        };
        //  "reasoning function_call message"
        const auto input_sent = [&](qsizetype from){
            QStringList types;
            const QJsonArray input = body_sent().value("input").toArray();
            for (qsizetype index = from; index < input.size(); index++){
                const QJsonObject item = input.at(index).toObject();
                types.append(item.contains("type") ? item.value("type").toString() : item.value("role").toString());
            }
            return types.join(' ');
        };

        ClaudeReply reply = ask();
        check(
            reply.ok && transport.requests.size() == 1 &&
            transport.requests[0].url.toString() == "https://api.openai.com/v1/responses",
            ("OpenAI is asked at its own address: " + reply.error_message).toLatin1().constData()
        );
        const std::vector<HttpHeader>& headers = transport.requests.front().headers;
        check(
            headers.size() == 2 && headers[0].name == "authorization" && headers[0].value == "Bearer sk-proj-test" &&
            headers[1].name == "content-type",
            "OpenAI gets its own key, and nothing of Claude's"
        );
        const QJsonObject body = body_sent();
        QStringList fields = body.keys();
        fields.sort();
        check(
            fields.join(' ') == "input instructions max_output_tokens model reasoning store stream tools" &&
            body.value("model").toString() == "gpt-6.2-sol" && body.value("instructions").toString() == "You play." &&
            body.value("max_output_tokens").toInt() == 32000 && body.value("stream").toBool() &&
            body.value("store").isBool() && !body.value("store").toBool() &&
            body.value("reasoning").toObject().value("effort").toString() == "low",
            ("a request as OpenAI wants it, which it does not keep: " + fields.join(' ')).toLatin1().constData()
        );
        const QJsonObject tool = body.value("tools").toArray().at(0).toObject();
        check(
            tool.value("type").toString() == "function" && tool.value("name").toString() == "look" &&
            tool.value("parameters").toObject().value("type").toString() == "object" &&
            tool.value("strict").isBool() && !tool.value("strict").toBool() && !tool.contains("input_schema"),
            "a tool as OpenAI wants it"
        );
        const QJsonArray input = body.value("input").toArray();
        check(
            input_sent(0) == "user assistant function_call function_call function_call_output function_call_output user" &&
            input.at(3).toObject().value("arguments").toString() == "{\"x\":1}" &&
            input.at(3).toObject().value("call_id").toString() == "b" &&
            !transport.requests.back().body.contains("Hm.") && !transport.requests.back().body.contains("of-claude"),
            ("a conversation with Claude goes on, without what Claude thought: " + input_sent(0)).toLatin1().constData()
        );
        const QJsonArray seen = input.at(4).toObject().value("output").toArray();
        const QJsonArray told = input.at(6).toObject().value("content").toArray();
        check(
            input.at(4).toObject().value("call_id").toString() == "a" && seen.size() == 2 &&
            seen.at(0).toObject().value("type").toString() == "input_text" &&
            seen.at(1).toObject().value("type").toString() == "input_image" &&
            seen.at(1).toObject().value("image_url").toString() == "data:image/jpeg;base64,AAAA" &&
            input.at(5).toObject().value("output").toString() == "Error: No." &&
            told.size() == 2 && told.at(1).toObject().value("type").toString() == "input_image",
            "a picture is the result of a tool, and a tool that failed says so"
        );

        check(
            reply.stop_reason == "tool_use" && reply.model == "gpt-6.2-sol" && reply.broken_tool_calls.isEmpty() &&
            text_shown == "The door is locked, so I look for the key first." && tools_shown == QStringList("look"),
            ("what OpenAI answers is shown as it comes in: " + text_shown).toLatin1().constData()
        );
        QStringList blocks;
        for (const QJsonValue& block : reply.content){
            blocks.append(block.toObject().value("type").toString());
        }
        check(
            blocks.join(' ') == "thinking text tool_use" &&
            reply.content.at(2).toObject().value("id").toString() == "call_1" &&
            reply.content.at(2).toObject().value("input").toObject().value("area").toString() == "whole screen",
            ("an answer of OpenAI in Claude's form: " + blocks.join(' ')).toLatin1().constData()
        );
        const double at_price = (1800 * 2 + 400 * 2.5 + 3100 * 0.1 + 240 * 10) / 1000000.0;
        check(
            reply.usage.input == 1800 && reply.usage.cache_write == 400 && reply.usage.cache_read == 3100 &&
            reply.usage.output == 240 && reply.usage.cost_known && about_equal(reply.usage.cost_usd, at_price) &&
            about_equal(spent, at_price),
            "what an answer of OpenAI cost: what it still had costs less"
        );

        //  The next request: the answer goes back as it came.
        const auto go_on = [&](const QJsonArray& answer, const char* call){
            request.messages = start;
            request.messages.append(QJsonObject{{"role", "assistant"}, {"content", answer}});
            request.messages.append(QJsonObject{{"role", "user"}, {"content", QJsonArray{
                QJsonObject{{"type", "tool_result"}, {"tool_use_id", call}, {"content", QJsonArray{text_of("Seen.")}}},
            }}});
        };
        const QJsonArray answered = reply.content;
        go_on(answered, "call_1");
        ask();
        check(
            input_sent(7) == "reasoning message function_call function_call_output" &&
            transport.requests.back().body.contains("\"encrypted_content\":\"thought-of-gpt\"") &&
            body_sent().value("input").toArray().last().toObject().value("output").toString() == "Seen.",
            ("what OpenAI's model thought goes back to it: " + input_sent(7)).toLatin1().constData()
        );
        go_on(QJsonArray{answered.at(0), answered.at(1)}, "call_1");
        ask();
        check(
            input_sent(7) == "assistant function_call_output",
            "but not once a part of that answer was left out"
        );

        //  The same answer however it comes in.
        const auto read = [](const QByteArray& stream, qsizetype piece){
            std::pair<MessageStream, QString> both;
            MessageStream& out = both.first;
            QString& shown = both.second;
            out.on_text = [&shown](const QString& text){
                shown += text;
            };
            OpenAiStream in(out);
            for (qsizetype at = 0; at < stream.size(); at += piece){
                in.feed(stream.mid(at, piece));
            }
            in.finish();
            out.finish();
            out.on_text = nullptr;
            return both;
        };
        const auto by_byte = read(transport.stream, 1);
        const auto at_once = read(make_openai_stream(said, false).replace("\n", "\r\n"), 1000000);
        check(
            by_byte.first.complete() && by_byte.first.content() == answered &&
            at_once.first.complete() && at_once.first.content() == answered && at_once.second == by_byte.second,
            "an answer of OpenAI in pieces, and one that only comes at its end"
        );
        const auto two_texts = read(make_openai_stream(QJsonArray{text_of("One."), text_of("Two.")}), 100);
        check(two_texts.second == "One.\n\nTwo." && two_texts.first.stop_reason() == "end_turn", "two texts are two paragraphs");
        const auto broken_off = read(transport.stream.left(transport.stream.indexOf("event: response.completed")), 100);
        check(!broken_off.first.complete() && !broken_off.first.failed(), "an answer that breaks off is not taken for a whole one");

        //  Cut off, refused, or with nothing in it.
        const auto ending = [&](QByteArray stream, const char* status, const char* details){
            const qsizetype at = stream.indexOf("event: response.completed");
            QByteArray end = stream.mid(at);
            end.replace("response.completed", QByteArray("response.") + status);
            end.replace("\"status\":\"completed\",\"usage\"", QByteArray("\"status\":\"") + status + "\",\"usage\"");
            end.replace("\"incomplete_details\":null", QByteArray("\"incomplete_details\":") + details);
            return stream.left(at) + end;
        };
        const auto cut_off = read(ending(transport.stream, "incomplete", "{\"reason\":\"max_output_tokens\"}"), 100);
        const QJsonObject no_thought = cut_off.first.content().at(0).toObject();
        check(
            cut_off.first.complete() && cut_off.first.stop_reason() == "max_tokens" &&
            no_thought.value("type").toString() == "thinking" && no_thought.value("signature").toString().isEmpty() &&
            cut_off.first.usage().output == 240,
            "an answer that is cut off, without the thought of half an answer"
        );
        const auto filtered = read(ending(transport.stream, "incomplete", "{\"reason\":\"content_filter\"}"), 100);
        QByteArray refusal = make_openai_stream(QJsonArray{text_of("I cannot help with that.")});
        refusal.replace("response.output_text.delta", "response.refusal.delta");
        refusal.replace("\"type\":\"output_text\"", "\"type\":\"refusal\"").replace("\"text\":\"I cannot", "\"refusal\":\"I cannot");
        const auto refused = read(refusal, 100);
        check(
            filtered.first.stop_reason() == "refusal" && refused.first.stop_reason() == "refusal" &&
            refused.second == "I cannot help with that.",
            ("OpenAI refuses, in its own words: " + refused.second).toLatin1().constData()
        );
        const auto nothing = read(make_openai_stream(QJsonArray()), 100);
        check(nothing.first.complete() && nothing.first.content().isEmpty(), "an answer with only a thought is empty");

        //  An answer that OpenAI did not end: it is billed all the same, but
        //  only its end would have said how much.
        {
            const double pictures = 2 * 1200 * 2 / 1000000.0;
            const QByteArray whole = transport.stream;
            request.messages = start;
            spent = 0;
            std::shared_ptr<HttpCall> stopped;
            QEventLoop wait;
            ClaudeEvents events;
            events.text = [&](const QString&){
                stopped->abort();
                QTimer::singleShot(50, &wait, &QEventLoop::quit);
            };
            bool came = false;
            stopped = client.send(request, events, [&](const ClaudeReply&){
                came = true;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            check(
                !came && spent > pictures && spent < pictures * 1.2,
                ("an answer of OpenAI that is stopped halfway counts for what was sent: $" + QString::number(spent, 'f', 6)).toLatin1().constData()
            );

            transport.stream = whole.left(whole.indexOf("event: response.completed"));
            spent = 0;
            const size_t before = transport.requests.size();
            reply = ask();
            const double times = (double)(transport.requests.size() - before);
            check(
                !reply.ok && times >= 1 && spent > times * pictures && spent < times * pictures * 1.4,
                ("and so does one that breaks off: $" + QString::number(spent, 'f', 6)).toLatin1().constData()
            );

            transport.stream =
                "data: {\"type\":\"response.created\",\"response\":{\"id\":\"r\",\"model\":\"gpt-6.2-sol\"}}\n\n"
                "data: {\"type\":\"response.failed\",\"response\":{\"status\":\"failed\",\"error\":"
                "{\"code\":\"invalid_prompt\",\"message\":\"No.\"},\"usage\":{\"input_tokens\":5000,"
                "\"input_tokens_details\":{\"cached_tokens\":4000},\"output_tokens\":10}}}\n\n";
            spent = 0;
            reply = ask();
            check(
                !reply.ok && about_equal(spent, (1000 * 2 + 4000 * 0.1 + 10 * 10) / 1000000.0),
                "one that failed counts for what OpenAI says"
            );
            transport.stream = whole;
        }

        //  What goes wrong.
        request.messages = start;
        const auto error_of = [](const char* type, const char* code, const char* message){
            return QByteArray("{\"error\":{\"type\":\"") + type + "\",\"code\":\"" + code + "\",\"param\":null,\"message\":\"" + message + "\"}}";
        };
        const auto tries = [&](int status, const QByteArray& error, ClaudeReply& got){
            transport.errors = {{status, error}};
            const size_t before = transport.requests.size();
            got = ask();
            transport.errors.clear();
            return transport.requests.size() - before;
        };
        size_t made = tries(429, error_of("rate_limit_error", "rate_limit_exceeded", "Rate limit reached"), reply);
        check(made == 2 && reply.ok, "too many requests: OpenAI is asked again");
        made = tries(503, error_of("service_unavailable_error", "server_is_overloaded", "Overloaded"), reply);
        check(made == 2 && reply.ok, "OpenAI is busy: it is asked again");
        made = tries(429, error_of("insufficient_quota", "insufficient_quota", "You exceeded your current quota"), reply);
        check(
            made == 1 && !reply.ok && reply.status == 402 && reply.error_message.contains("credit at OpenAI"),
            ("without credit OpenAI is not asked again: " + reply.error_message).toLatin1().constData()
        );
        made = tries(400, error_of("invalid_request_error", "invalid_encrypted_content", "The encrypted content could not be verified."), reply);
        check(made == 2 && reply.ok, "a thought that it does not take back is left out");
        go_on(answered, "call_1");
        ask();
        check(
            input_sent(7) == "assistant function_call function_call_output" &&
            !transport.requests.back().body.contains("thought-of-gpt"),
            ("and stays left out: " + input_sent(7)).toLatin1().constData()
        );
        request.messages = start;
        {
            //  Halfway an answer.
            const QByteArray whole = transport.stream;
            const QByteArray begun = whole.left(whole.indexOf("event: response.function_call_arguments"));
            transport.stream = begun +
                "event: response.failed\ndata: {\"type\":\"response.failed\",\"response\":{\"status\":\"failed\",\"error\":"
                "{\"code\":\"insufficient_quota\",\"message\":\"No quota left\"}}}\n\n";
            const size_t before = transport.requests.size();
            reply = ask();
            check(
                !reply.ok && reply.status == 402 && transport.requests.size() == before + 1 &&
                reply.error_message.contains("No quota left"),
                ("an answer that fails halfway: " + reply.error_message).toLatin1().constData()
            );
            transport.stream = begun +
                "event: error\ndata: {\"type\":\"error\",\"code\":\"server_error\",\"message\":\"Sorry\",\"param\":null}\n\n";
            const size_t first = transport.requests.size();
            reply = ask();
            check(
                !reply.ok && transport.requests.size() > first + 1 && reply.error_message.contains("busy or out of order"),
                "and one that fails at OpenAI's own fault is asked for again"
            );
            transport.stream = whole;
        }
        made = tries(429, error_of("x", "organization_usage_limit_exceeded", "Limit"), reply);
        check(made == 1 && !reply.ok && reply.status == 402, "at a limit of the account OpenAI is not asked again");
        gpt.key.clear();
        {
            const size_t before = transport.requests.size();
            reply = ask();
            check(
                !reply.ok && reply.error_type == "no_key" && reply.error_message.contains("no key of OpenAI") &&
                transport.requests.size() == before,
                "without a key of OpenAI nothing is asked, also not Claude"
            );
        }
        const auto words = [&](int status, const char* type, const char* code, const char* message){
            const OpenAiError error = read_openai_error(status, error_of(type, code, message));
            return openai_error_text(error.type, error.message, error.code);
        };
        check(
            words(401, "invalid_request_error", "invalid_api_key", "Incorrect API key").contains("did not accept the key") &&
            words(429, "x", "project_spend_limit_exceeded", "Limit").contains("spending limit") &&
            words(429, "x", "rate_limit_exceeded", "Limit").contains("slow down") &&
            words(400, "invalid_request_error", "", "Your organization must be verified to stream this model.").contains("to be verified") &&
            words(400, "invalid_request_error", "context_length_exceeded", "Too long").contains("too large for this AI") &&
            words(404, "invalid_request_error", "model_not_found", "No such model").contains("does not know this model") &&
            words(403, "x", "unsupported_country_region_territory", "Country not supported").contains("not available in your country") &&
            words(403, "invalid_request_error", "missing_scope", "No.").contains("this key may not do that") &&
            words(401, "invalid_request_error", "", "You have insufficient permissions for this operation. Missing scopes: x")
                .contains("this key may not do that") &&
            words(429, "x", "organization_usage_limit_exceeded", "Limit").contains("spending limit") &&
            words(429, "x", "billing_hard_limit_reached", "Limit").contains("spending limit") &&
            openai_error_text("network", "Host not found", QString()).contains("No answer from OpenAI") &&
            read_openai_error(502, "<html>Bad gateway</html>").type == "overloaded_error",
            "words for the user when OpenAI fails"
        );

        //  The list of models, as the test of a key.
        const auto list = [&](int status, const QByteArray& answer){
            OpenAiList came;
            came.error = "no answer";
            QEventLoop wait;
            transport.errors = {{status, answer}};
            const std::shared_ptr<HttpCall> asked = list_openai_models(transport, "sk-proj-test", [&](const OpenAiList& got){
                came = got;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            wait.exec();
            transport.errors.clear();
            return came;
        };
        const OpenAiList all = list(200, OPENAI_MODELS);
        check(all.error.isEmpty() && all.models.size() == 4 && all.ids.size() == 11, "OpenAI's list for a key");
        const auto hidden = [&](const OpenAiList& got){
            return got.error.isEmpty() && got.ids.isEmpty() && got.models.size() == openai_models().size();
        };
        check(
            hidden(list(403, error_of("invalid_request_error", "missing_scope", "Missing scopes: api.model.read"))) &&
            hidden(list(401, error_of("invalid_request_error", "", "You have insufficient permissions for this operation."))),
            "a key that may not see the list can still work"
        );
        const OpenAiList wrong_key = list(401, error_of("invalid_request_error", "invalid_api_key", "Incorrect API key provided"));
        const OpenAiList abroad = list(403, error_of("x", "unsupported_country_region_territory", "Country not supported"));
        check(
            wrong_key.error_type == "authentication_error" && wrong_key.error.contains("did not accept the key") &&
            abroad.error_type == "permission_error" && abroad.error.contains("not available in your country") &&
            list(500, "").error_type == "overloaded_error",
            "but not a wrong key, or one from a country that OpenAI does not serve"
        );
    }

    //  Signing in with ChatGPT: what OpenAI gives, and what is not for this
    //  program.
    {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const QString client = "client-1";
        const auto signed_in = [&](const QJsonObject& claims, ChatGptAccount account, QJsonObject also = {}){
            QJsonObject answer = chatgpt_tokens("access-1", "refresh-1", made_up_token(claims));
            for (auto field = also.begin(); field != also.end(); ++field){
                answer[field.key()] = field.value();
            }
            account.client = client;
            const QByteArray nonce = "nonce-1";
            const QString error = read_chatgpt_tokens(QJsonDocument(answer).toJson(), now, &nonce, account);
            return std::make_pair(account, error);
        };
        const QJsonObject good = claims_for(client, "user-1", "nonce-1");
        const auto with = [&](const char* name, const QJsonValue& value){
            QJsonObject claims = good;
            claims[QLatin1String(name)] = value;
            return claims;
        };
        const auto [account, error] = signed_in(good, ChatGptAccount());
        const ChatGptAccount again = ChatGptAccount::read(account.text());
        check(
            error.isEmpty() && again.signed_in() && again.client == client && again.user == "user-1" &&
            again.name == TestBackend::CHATGPT_NAME && again.access == "access-1" && again.refresh == "refresh-1" &&
            again.expires == now + 3600 && !ChatGptAccount::read("").signed_in(),
            ("what a sign-in with ChatGPT gives, and as it is kept: " + error).toLatin1().constData()
        );
        const auto refused = [&](const QJsonObject& claims){
            const auto [none, why] = signed_in(claims, ChatGptAccount());
            return !none.signed_in() && why.contains("not about this sign-in");
        };
        check(
            refused(with("nonce", "nonce-2")) && refused(with("aud", "another-client")) &&
            refused(with("iss", "https://example.com")) && refused(with("sub", "")) && refused(QJsonObject()) &&
            signed_in(with("aud", QJsonArray{"another-client", client}), ChatGptAccount()).second.isEmpty(),
            "a token of another sign-in or of another program is not taken"
        );
        ChatGptAccount before;
        before.user = "user-2";
        check(
            signed_in(good, before).second.contains("another ChatGPT account") &&
            signed_in(good, ChatGptAccount(), QJsonObject{{"scope", "openid email"}}).second.contains("Plus or Pro") &&
            signed_in(good, ChatGptAccount(), QJsonObject{{"access_token", ""}}).second.contains("no token"),
            "another account than before, or one without a plan, is told"
        );
        const std::vector<ModelChoice> models = read_chatgpt_models(CHATGPT_MODELS);
        check(
            models.size() == 3 && models[0].id == "gpt-6.2-sol" && models[0].name == "GPT-6.2 Sol" && models[0].facts.pictures &&
            models[1].facts.pictures && models[2].name == "gpt-6-blind" && !models[2].facts.pictures &&
            model_facts_text(models[0].facts).contains("toward your ChatGPT plan") && read_chatgpt_models("<html>").empty(),
            "the models of a ChatGPT plan"
        );
        const QString secret = made_up_token(good);
        check(
            !scrub_private_text("token " + secret + " end").contains(secret.section('.', 1, 1)) &&
            scrub_private_text("token " + secret + " end").endsWith(" end"),
            "a token of a sign-in does not end up in a report"
        );
    }

    //  The browser: the whole sign-in, and who comes by in the meantime.
    {
        ScriptedTransport transport;
        ChatGptAccount got;
        QString error = "no answer";
        QEventLoop wait;
        ChatGptLogin login(transport, ChatGptAccount(), [&](const ChatGptAccount& account, const QString& why){
            got = account;
            error = why;
            wait.quit();
        });
        const QUrl page = login.start();
        const QUrlQuery asked(page);
        const QUrl back(field_of(asked, "redirect_uri"));
        check(
            page.toString().startsWith("https://auth.openai.com/api/accounts/authorize?") && back.host() == "127.0.0.1" &&
            back.path() == "/auth/callback" && field_of(asked, "client_id") == "dynamic_agent_client" &&
            field_of(asked, "agent_name_hint") == "AIPlaysAll" && field_of(asked, "ext_agent_host_id").startsWith("urn:uuid:") &&
            field_of(asked, "scope").split(' ').contains("chatgpt.tokens.use.direct") &&
            field_of(asked, "resource") == "https://api.openai.com/v1" && field_of(asked, "code_challenge_method") == "S256" &&
            field_of(asked, "nonce") != field_of(asked, "state") && field_of(asked, "state").size() >= 40,
            ("the page to sign in with ChatGPT: " + page.toString()).toLatin1().constData()
        );
        const auto browse = [&](const QByteArray& target){
            QTcpSocket browser;
            QEventLoop reading;
            QObject::connect(&browser, &QTcpSocket::disconnected, &reading, &QEventLoop::quit);
            QObject::connect(&browser, &QTcpSocket::connected, &browser, [&]{
                browser.write("GET " + target + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
            });
            browser.connectToHost(QString("127.0.0.1"), (quint16)back.port());
            QTimer::singleShot(5000, &reading, &QEventLoop::quit);
            reading.exec();
            return QString::fromLatin1(browser.readAll().left(12));
        };
        transport.errors = {{200, QJsonDocument(chatgpt_tokens(
            "access-1", "refresh-1", made_up_token(claims_for("client-1", "user-1", field_of(asked, "nonce").toLatin1()))
        )).toJson()}};
        const QString stranger = browse("/auth/callback?code=stolen&state=guessed&client_id=client-1");
        check(
            stranger == "HTTP/1.1 404" && browse("/favicon.ico") == "HTTP/1.1 404" && transport.requests.empty() && error == "no answer",
            "somebody else's page does not end the sign-in"
        );
        const QString came = browse("/auth/callback?code=a%2Bcode&client_id=client-1&state=" + field_of(asked, "state").toLatin1());
        QTimer::singleShot(5000, &wait, &QEventLoop::quit);
        if (error == "no answer"){
            wait.exec();
        }
        const QUrlQuery sent = transport.requests.empty() ? QUrlQuery() : form_of(transport.requests.front().body);
        check(
            came == "HTTP/1.1 200" && error.isEmpty() && got.signed_in() && got.client == "client-1" && got.host.startsWith("urn:uuid:") &&
            transport.requests.size() == 1 && transport.requests[0].url.toString() == "https://auth.openai.com/api/accounts/oauth/token" &&
            field_of(sent, "code") == "a+code" && field_of(sent, "redirect_uri") == back.toString() &&
            field_of(sent, "grant_type") == "authorization_code" &&
            QString::fromLatin1(BrowserLogin::challenge_of(field_of(sent, "code_verifier").toLatin1())) == field_of(asked, "code_challenge"),
            ("signing in with ChatGPT: " + came + " " + error).toLatin1().constData()
        );

        //  Once more, with what was kept of the first time. The user says no.
        got.sign_out();
        const ChatGptAccount kept = got;
        ChatGptLogin second(transport, kept, [&](const ChatGptAccount& account, const QString& why){
            got = account;
            error = why;
            wait.quit();
        });
        const QUrl next = second.start();
        const QUrlQuery asks(next);
        check(
            field_of(asks, "client_id") == "client-1" && !asks.hasQueryItem("agent_name_hint") &&
            field_of(asks, "login_hint") == TestBackend::CHATGPT_NAME && field_of(asks, "ext_agent_host_id") == kept.host &&
            field_of(asks, "state") != field_of(asked, "state"),
            "the second time OpenAI knows this program"
        );
        {
            QTcpSocket browser;
            QObject::connect(&browser, &QTcpSocket::connected, &browser, [&]{
                browser.write("GET /auth/callback?error=access_denied&state=" + field_of(asks, "state").toLatin1() + " HTTP/1.1\r\n\r\n");
            });
            error = "no answer";
            browser.connectToHost(QString("127.0.0.1"), (quint16)QUrl(field_of(asks, "redirect_uri")).port());
            QTimer::singleShot(5000, &wait, &QEventLoop::quit);
            wait.exec();
        }
        check(
            error.contains("was not completed") && !got.signed_in() && got.client == "client-1" && transport.requests.size() == 1,
            ("who says no in the browser is not signed in: " + error).toLatin1().constData()
        );
    }

    //  Its tokens: each lasts an hour, and each renews once.
    {
        const QString path = folder + "/Assistant-SelfTest-ChatGpt.json";
        QFile::remove(path);
        ScriptedTransport transport;
        SecretStore store(path);
        ChatGptTokens tokens(transport, store, folder + "/Assistant-SelfTest-ChatGpt.lock");
        const auto wait_for = [](const std::function<bool()>& done){
            QEventLoop wait;
            QTimer look;
            QObject::connect(&look, &QTimer::timeout, &wait, [&]{
                if (done()){
                    wait.quit();
                }
            });
            look.start(5);
            QTimer::singleShot(5000, &wait, &QEventLoop::quit);
            if (!done()){
                wait.exec();
            }
        };
        const auto next = [](const char* access, const char* refresh){
            return std::make_pair(200, QJsonDocument(chatgpt_tokens(access, refresh, QString())).toJson());
        };
        bool passes = false;
        int ended = 0;
        tokens.on_end = [&]{
            ended++;
        };
        const auto get = [&](const QString& refused){
            std::pair<QString, QString> got;
            bool came = false;
            tokens.get(refused, [&](const QString& token, const QString& error, bool may_pass){
                got = {token, error};
                passes = may_pass;
                came = true;
            });
            wait_for([&]{ return came; });
            return got;
        };
        QString error;
        check(get(QString()).second.contains("not signed in") && transport.requests.empty(), "no token without a sign-in");
        ChatGptAccount account;
        account.host = "urn:uuid:1";
        account.client = "client-1";
        account.user = "user-1";
        account.name = TestBackend::CHATGPT_NAME;
        account.access = "access-1";
        account.refresh = "refresh-1";
        account.expires = QDateTime::currentSecsSinceEpoch() + 3600;
        check(
            tokens.keep(account, error) && get(QString()).first == "access-1" && get("access-0").first == "access-1" &&
            transport.requests.empty(),
            "a token is used as long as it lasts"
        );
        {
            std::vector<QString> got;
            transport.errors = {next("access-2", "refresh-2")};
            for (int time = 0; time < 2; time++){
                tokens.get("access-1", [&](const QString& token, const QString&, bool){
                    got.push_back(token);
                });
            }
            wait_for([&]{ return got.size() == 2; });
            const QUrlQuery sent = transport.requests.empty() ? QUrlQuery() : form_of(transport.requests.back().body);
            check(
                got == std::vector<QString>{"access-2", "access-2"} && transport.requests.size() == 1 &&
                field_of(sent, "grant_type") == "refresh_token" && field_of(sent, "refresh_token") == "refresh-1" &&
                field_of(sent, "client_id") == "client-1",
                "two requests with a token that is over get the next one, which is asked for once"
            );
            SecretStore later(path);
            const ChatGptAccount saved = ChatGptAccount::read(later.get(Secret::CHATGPT_ACCOUNT));
            check(saved.refresh == "refresh-2" && saved.access == "access-2" && saved.host == account.host, "and it is kept for a new start");
        }
        account = tokens.account();
        account.expires = QDateTime::currentSecsSinceEpoch() + 30;
        tokens.keep(account, error);
        transport.errors = {{503, "<html>"}};
        const size_t until_now = transport.requests.size();
        check(
            get(QString()).first == "access-2" && transport.requests.size() == until_now + 1,
            "OpenAI does not answer: the token is used until its time is over"
        );
        transport.errors = {{503, "<html>"}};
        const std::pair<QString, QString> not_taken = get("access-2");
        const bool passes_then = passes;
        account.expires = QDateTime::currentSecsSinceEpoch() - 5;
        tokens.keep(account, error);
        transport.errors = {{503, "<html>"}};
        const std::pair<QString, QString> busy = get(QString());
        check(
            not_taken.first.isEmpty() && passes_then && busy.first.isEmpty() && !busy.second.isEmpty() && passes &&
            tokens.account().refresh == "refresh-2" && ended == 0,
            ("and then it is told, still signed in: " + busy.second).toLatin1().constData()
        );
        {
            //  Another start of the program did it in the meantime.
            SecretStore other(path);
            ChatGptAccount theirs = account;
            theirs.access = "access-3";
            theirs.refresh = "refresh-3";
            theirs.expires = QDateTime::currentSecsSinceEpoch() + 3600;
            other.set(Secret::CHATGPT_ACCOUNT, theirs.text(), error);
            const size_t before = transport.requests.size();
            check(
                get(QString()).first == "access-3" && tokens.account().refresh == "refresh-3" && transport.requests.size() == before,
                "the token that another start of the program got is taken over"
            );
        }
        transport.errors = {{400, "{\"error\":\"invalid_grant\",\"error_description\":\"No.\"}"}};
        const std::pair<QString, QString> over = get("access-3");
        const size_t asked = transport.requests.size();
        check(
            over.second.contains("not signed in") && !passes && ended == 1 && !tokens.account().signed_in() &&
            tokens.account().client == "client-1" &&
            get(QString()).first.isEmpty() && transport.requests.size() == asked,
            "a sign-in that OpenAI ended is told, and not asked for again"
        );
        const auto sign_out = [&](const char* where, int status){
            account.access = "access-4";
            account.refresh = "refresh-4";
            tokens.keep(account, error);
            transport.requests.clear();
            transport.errors = {{200, QByteArray("{\"revocation_endpoint\":\"") + where + "\"}"}, {status, "{}"}};
            int confirmed = -1;
            tokens.sign_out(error, [&](bool yes){
                confirmed = yes ? 1 : 0;
            });
            const bool at_once = !tokens.account().signed_in();
            wait_for([&]{ return confirmed >= 0; });
            transport.errors.clear();
            return at_once ? confirmed : -2;
        };
        check(
            sign_out("https://auth.openai.com/api/accounts/oauth/revoke", 200) == 1 && transport.requests.size() == 2 &&
            field_of(form_of(transport.requests[1].body), "token") == "refresh-4" &&
            sign_out("https://auth.openai.com/api/accounts/oauth/revoke", 500) == 0 &&
            sign_out("https://example.com/revoke", 200) == 0 && transport.requests.size() == 1,
            "signing out ends it here at once, and then at OpenAI alone"
        );
        QFile::remove(path);
    }

    //  A request on a ChatGPT plan.
    {
        ScriptedTransport transport;
        transport.stream = make_openai_stream(QJsonArray{
            QJsonObject{{"type", "text"}, {"text", "A door."}},
            QJsonObject{{"type", "tool_use"}, {"id", "call_1"}, {"name", "look"}, {"input", QJsonObject()}},
        });
        OtherModel plan;
        static_cast<ModelFacts&>(plan) = read_chatgpt_models(CHATGPT_MODELS).front().facts;
        plan.service = AiService::CHATGPT;
        plan.base_url = OPENAI_URL;
        plan.model = "gpt-6.2-sol";
        plan.name = "GPT-6.2 Sol";
        plan.key = "access-0";
        ClaudeClient client(transport, []{
            return QString("sk-ant-not-for-openai");
        });
        client.set_retry_scale(0);
        double spent = 0;
        client.set_spending(
            []{
                return QString("The limit of the day is reached.");
            },
            [&](const Usage& used){
                spent += used.cost_usd;
            }
        );
        client.set_other_model([&plan](AiUse){
            return plan;
        });
        int number = 1;
        int busy = 0;
        client.set_token_source([&](const QString& refused, ClaudeClient::TokenDone done){
            if (busy > 0){
                busy--;
                done(QString(), "busy", true);
                return;
            }
            if (refused == "access-" + QString::number(number)){
                number++;
            }
            done(number > 90 ? QString() : "access-" + QString::number(number), "signed out", false);
        });
        ClaudeRequest request;
        request.model = "claude-sonnet-5-6";
        request.max_tokens = 32000;
        request.effort = "low";
        request.system = "You play.";
        request.use = AiUse::PLAY;
        request.tools = QJsonArray{QJsonObject{
            {"name", "look"}, {"description", "Looks."}, {"input_schema", QJsonObject{{"type", "object"}}},
        }};
        request.messages = QJsonArray{
            QJsonObject{{"role", "user"}, {"content", "Play."}},
            QJsonObject{{"role", "assistant"}, {"content", QJsonArray{
                QJsonObject{{"type", "tool_use"}, {"id", "a"}, {"name", "look"}, {"input", QJsonObject()}},
            }}},
            QJsonObject{{"role", "user"}, {"content", QJsonArray{
                QJsonObject{{"type", "tool_result"}, {"tool_use_id", "a"}, {"content", "Seen."}},
            }}},
        };
        const auto ask = [&]{
            QEventLoop wait;
            ClaudeReply answered;
            answered.error_message = "no answer";
            const std::shared_ptr<HttpCall> asked = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                answered = answer;
                wait.quit();
            });
            QTimer::singleShot(10000, &wait, &QEventLoop::quit);
            if (answered.error_message == "no answer"){
                wait.exec();
            }
            return answered;
        };
        const auto bearer = [&](size_t index){
            for (const HttpHeader& header : transport.requests.at(index).headers){
                if (header.name == "authorization"){
                    return QString::fromLatin1(header.value);
                }
            }
            return QString();
        };
        ClaudeReply reply = ask();
        const QJsonObject body = QJsonDocument::fromJson(transport.requests.back().body).object();
        QStringList fields = body.keys();
        fields.sort();
        const QJsonObject group = body.value("tools").toArray().at(0).toObject();
        check(
            reply.ok && transport.requests.size() == 1 && transport.requests[0].url.toString() == "https://api.openai.com/v1/responses" &&
            bearer(0) == "Bearer access-1" && fields.join(' ') == "input instructions model reasoning store stream tools" &&
            !body.value("store").toBool(true) && body.value("stream").toBool() && body.value("input").isArray(),
            ("a request on a ChatGPT plan, without what it refuses: " + fields.join(' ') + " " + reply.error_message).toLatin1().constData()
        );
        check(
            body.value("tools").toArray().size() == 1 && group.value("type").toString() == "namespace" &&
            group.value("tools").toArray().at(0).toObject().value("name").toString() == "look" &&
            body.value("input").toArray().at(1).toObject().value("namespace").toString() == group.value("name").toString() &&
            reply.stop_reason == "tool_use" && reply.content.last().toObject().value("name").toString() == "look",
            "its tools are in a group, and are called by their own name"
        );
        check(
            reply.usage.cost_known && reply.usage.cost_usd == 0 && spent == 0 && reply.usage.tokens() > 0,
            "it costs nothing, and the cost limits do not stop it"
        );

        const auto error_of = [](const char* type, const char* code, const char* message){
            return QByteArray("{\"error\":{\"type\":\"") + type + "\",\"code\":\"" + code + "\",\"message\":\"" + message + "\"}}";
        };
        const auto after = [&](std::vector<std::pair<int, QByteArray>> errors){
            transport.requests.clear();
            transport.errors = std::move(errors);
            const ClaudeReply answered = ask();
            transport.errors.clear();
            return answered;
        };
        const QByteArray expired = error_of("authentication_error", "token_expired", "Your token has expired.");
        reply = after({{401, expired}});
        check(
            reply.ok && transport.requests.size() == 2 && bearer(0) == "Bearer access-1" && bearer(1) == "Bearer access-2",
            "a token that is over: once more with the next one"
        );
        reply = after({{401, expired}, {401, expired}});
        check(
            !reply.ok && transport.requests.size() == 2 && reply.error_message.contains("Sign in again"),
            ("and only once: " + reply.error_message).toLatin1().constData()
        );
        reply = after({{429, error_of("rate_limit_error", "subscription_sharing_usage_limit_exceeded", "Later.")}});
        check(
            !reply.ok && transport.requests.size() == 1 && reply.error_message.contains("used up for now"),
            ("a plan that is used up is not asked again: " + reply.error_message).toLatin1().constData()
        );
        reply = after({{403, error_of("permission_error", "subscription_sharing_user_not_eligible", "No.")}});
        check(!reply.ok && transport.requests.size() == 1 && reply.error_message.contains("Plus or Pro"), "a plan that does not have this");
        reply = after({{503, error_of("server_error", "subscription_sharing_usage_unavailable", "Busy.")}});
        check(reply.ok && transport.requests.size() == 2, "OpenAI does not know for a moment: it is asked again");
        busy = 2;
        reply = after({});
        const bool survived = reply.ok && transport.requests.size() == 1 && busy == 0;
        busy = 1000;
        reply = after({});
        check(
            survived && !reply.ok && reply.error_type == "network" && reply.error_message == "busy" && transport.requests.empty() &&
            busy > 900,
            "a sign-in that cannot be renewed for a moment does not end a request, one that stays so does"
        );
        busy = 0;

        request.use = AiUse::VIEWERS;
        reply = after({});
        check(
            !reply.ok && transport.requests.empty() && reply.error_type == "not_for_viewers" &&
            reply.error_message.contains("viewers of the stream"),
            "what viewers of the stream start does not go to the user's plan"
        );
        plan.service = AiService::OPENAI;
        plan.key = "sk-proj-test";
        client.set_spending(nullptr, nullptr);
        reply = after({});
        check(reply.ok && bearer(0) == "Bearer sk-proj-test", "but it does to a key of OpenAI");
        plan.service = AiService::CHATGPT;
        request.use = AiUse::CHAT;
        number = 91;
        reply = after({});
        check(!reply.ok && transport.requests.empty() && reply.error_message == "signed out", "signed out in the meantime: nothing is asked");
    }

    //  Text files: their line ends and the mark in front come back as they were.
    {
        const QByteArray samples[] = {
            QByteArray("a\r\nb\r\n"), QByteArray("a\nb\n"), QByteArray("a\nb"),
            QByteArray("\xEF\xBB\xBF" "a\r\n\r\nb\r\n"), QByteArray(),
        };
        bool same = true;
        for (const QByteArray& sample : samples){
            const TextFile file = TextFile::from_bytes(sample);
            same = same && file.valid && file.to_bytes() == sample;
        }
        check(same, "text files come back byte for byte");
        check(TextFile::from_bytes("a\r\nb\r\n").crlf && !TextFile::from_bytes("a\nb\n").crlf, "the kind of line end");
        check(!TextFile::from_bytes(QByteArray("a\0b", 3)).valid && !TextFile::from_bytes("caf\xE9\n").valid, "what is not text");

        QByteArray before;
        for (int line = 1; line <= 20; line++){
            before += "line " + QByteArray::number(line) + "\r\n";
        }
        QByteArray after = before;
        after.replace("line 10\r\n", "line ten\r\n");
        const QString diff = diff_text(before, after);
        check(diff.contains("@@ -7,7 +7,7 @@") && diff.contains("-line 10\n+line ten\n"), "the lines of a change");
        check(diff_text(before, before) == "(No change.)\n", "no change");

        check(branch_slug("Fix the party menu!") == "fix-the-party-menu", "a branch's name from a topic");
        check(branch_slug("???") == "change", "a branch's name from nothing usable");
        check(why_not_writable(QString::fromLatin1(TestBackend::SOURCE_FILE)).isEmpty(), "a source file can be changed");
        check(!why_not_writable(".github/workflows/aiplaysall-windows.yml").isEmpty(), "a workflow cannot be changed");
        check(!why_not_writable("../outside.cpp").isEmpty() && !why_not_writable("a/../b.cpp").isEmpty(), "a path outside cannot be changed");
        check(!why_not_writable("3rdParty/library/file.h").isEmpty(), "third-party code cannot be changed");
        check(!why_not_writable("SerialPrograms/Source/picture.png").isEmpty(), "a picture cannot be changed");

        const QByteArray log =
            "2026-11-14T05:19:36.3Z cl : Command line warning D9025 : overriding '/W4' with '/W0'\n"
            "2026-11-14T05:19:36.5Z D:\\a\\A\\A\\A\\SerialPrograms\\Source\\AIPlaysAll\\AIPlaysAll_Home.cpp(123): error C2065: 'foo': undeclared identifier\n"
            "2026-11-14T05:19:37.1Z ##[error]Process completed with exit code 1.\n";
        const QStringList errors = build_errors(log, 40);
        check(
            errors.size() == 2 &&
            errors.value(0) == "SerialPrograms\\Source\\AIPlaysAll\\AIPlaysAll_Home.cpp(123): error C2065: 'foo': undeclared identifier",
            "the errors of a build's log"
        );
    }

    //  The files of a build from before the rename: moved to their new names,
    //  and not over a file that has its new name already.
    {
        const QString older = folder + "/older-build";
        QDir().mkpath(older);
        const auto write = [&](const QString& name, const QByteArray& data){
            QFile file(older + "/" + name);
            if (file.open(QIODevice::WriteOnly)){
                file.write(data);
            }
        };
        const auto read = [&](const QString& name){
            QFile file(older + "/" + name);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(no file)");
        };
        write("PocketPilot-Assistant-Keys.json", "old keys");
        write("PocketPilot-Assistant.json", "old settings");
        write("AIPlaysAll-Assistant.json", "new settings");
        move_files_of_older_builds(older);
        check(
            read("AIPlaysAll-Assistant-Keys.json") == "old keys" && !QFile::exists(older + "/PocketPilot-Assistant-Keys.json"),
            "the keys of an older build come along under their new name"
        );
        check(
            read("AIPlaysAll-Assistant.json") == "new settings" && QFile::exists(older + "/PocketPilot-Assistant.json"),
            "a file that has its new name already is not replaced"
        );
    }

    //  The keys: kept in their file, back after a new start, never in the
    //  file as they are.
    {
        const QString path = folder + "/Assistant-SelfTest-Keys.json";
        QFile::remove(path);
        const QString key = "sk-ant-test-0123456789-ABCDEFGHIJ";
        const QString token = "github_pat_test_9876543210";
        QString error;
        {
            SecretStore store(path);
            check(!store.has(Secret::CLAUDE_API_KEY), "no key before one is saved");
            check(store.set(Secret::CLAUDE_API_KEY, "  " + key + "\n", error), "a key is saved");
            check(store.set(Secret::GITHUB_TOKEN, token, error), "a token is saved");
        }
        {
            SecretStore store(path);
            check(store.get(Secret::CLAUDE_API_KEY) == key, "the key is back after a new start");
            check(store.get(Secret::GITHUB_TOKEN) == token, "the token is back after a new start");
            check(!store.unreadable(Secret::CLAUDE_API_KEY), "the saved key can be read");
            //  Closed again before the store writes: Windows does not
            //  replace a file that is open.
            QByteArray content;
            {
                QFile file(path);
                if (file.open(QIODevice::ReadOnly)){
                    content = file.readAll();
                }
            }
            check(!content.isEmpty() && !content.contains(key.toUtf8()) && !content.contains(token.toUtf8()), "the keys' file does not show the keys");
#ifdef _WIN32
            //  Encrypted, not only encoded.
            check(!content.contains(key.toUtf8().toBase64()), "the keys' file is encrypted");
#endif
            check(store.set(Secret::CLAUDE_API_KEY, QString(), error) && !store.has(Secret::CLAUDE_API_KEY), "a key is forgotten");
        }
        {
            SecretStore store(path);
            check(!store.has(Secret::CLAUDE_API_KEY) && store.has(Secret::GITHUB_TOKEN), "a forgotten key stays forgotten");
        }
        QFile::remove(path);

        //  The passphrase (Windows only): off by default; with one, a new
        //  start has the keys locked until the passphrase is given.
        {
            SecretStore store(path);
            check(!store.has_passphrase() && !store.locked(), "no passphrase unless one is set");
            store.set(Secret::CLAUDE_API_KEY, key, error);
            store.set(Secret::GITHUB_TOKEN, token, error);
        }
        if (SecretStore::passphrase_supported()){
            {
                SecretStore store(path);
                check(!store.set_passphrase("short", error), "a passphrase of less than 8 characters is refused");
                check(store.set_passphrase("correct horse battery", error) && store.has_passphrase(), "a passphrase is set");
                check(store.get(Secret::CLAUDE_API_KEY) == key, "the key stays in use when it is locked");
            }
            {
                SecretStore store(path);
                check(!store.locked() && store.get(Secret::CLAUDE_API_KEY) == key, "in the same program the keys stay open");
            }
            SecretStore::lock_again();
            {
                SecretStore store(path);
                check(store.locked() && !store.has(Secret::CLAUDE_API_KEY) && !store.unreadable(Secret::CLAUDE_API_KEY),
                    "a new start has the keys locked, not unreadable");
                check(!store.set(Secret::GITHUB_TOKEN, "other", error), "no key is changed while locked");
                check(!store.unlock("wrong passphrase", error) && store.locked(), "a wrong passphrase does not open them");
                check(store.unlock("correct horse battery", error) && !store.locked() &&
                    store.get(Secret::CLAUDE_API_KEY) == key && store.get(Secret::GITHUB_TOKEN) == token,
                    "the passphrase opens them");
            }
            {
                SecretStore store(path);
                check(!store.locked() && store.get(Secret::GITHUB_TOKEN) == token, "once opened, every store of the program can read them");
                check(store.set_passphrase(QString(), error) && !store.has_passphrase(), "the passphrase is removed");
            }
            SecretStore::lock_again();
            {
                SecretStore store(path);
                check(!store.locked() && store.get(Secret::CLAUDE_API_KEY) == key, "without a passphrase the keys open by themselves again");
                store.set_passphrase("another passphrase", error);
            }
            SecretStore::lock_again();
            {
                SecretStore store(path);
                check(store.locked() && store.forget_locked(error) && !store.locked() && !store.has_passphrase() &&
                    !store.has(Secret::CLAUDE_API_KEY), "a forgotten passphrase: the keys are removed");
            }
            {
                SecretStore store(path);
                check(!store.locked() && !store.has(Secret::GITHUB_TOKEN) && !store.has_passphrase(), "and stay removed");
            }
        }else{
            SecretStore store(path);
            check(!store.set_passphrase("correct horse battery", error), "no passphrase on this system");
        }
        QFile::remove(path);

        //  Not remembered: the keys are in memory only. The file never has
        //  one, whatever is saved, and a new start has none.
        const auto file_text = [&]{
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        {
            SecretStore store(path);
            check(store.remembers(), "the keys are remembered unless it is switched off");
            check(store.set(Secret::CLAUDE_API_KEY, key, error), "a key is saved before it is switched off");
            check(!file_text().isEmpty() && file_text().contains("claude_api_key"), "a remembered key is in the file");
            check(store.set_remembers(false, error) && !store.remembers(), "remembering is switched off");
            check(store.get(Secret::CLAUDE_API_KEY) == key, "the key stays in use after it is switched off");
            check(
                !file_text().isEmpty() && !file_text().contains("claude_api_key") && !file_text().contains("github_token"),
                "switched off, the file has no key any more"
            );
            check(store.set(Secret::GITHUB_TOKEN, token, error) && store.get(Secret::GITHUB_TOKEN) == token, "a token is kept in memory");
            check(
                !file_text().contains("github_token") && !file_text().contains(token.toUtf8()) && !file_text().contains(key.toUtf8()),
                "a key that is not remembered is never written"
            );
            check(!store.protection_text().isEmpty() && store.protection_text().contains("memory"), "the note says the keys are in memory only");
        }
        {
            SecretStore store(path);
            check(!store.remembers(), "not remembering stays so after a new start");
            check(!store.has(Secret::CLAUDE_API_KEY) && !store.has(Secret::GITHUB_TOKEN), "a key that is not remembered is gone after a new start");
            check(!store.unreadable(Secret::CLAUDE_API_KEY), "no key is left that cannot be read");
            //  Back on: the key in use is written.
            check(store.set(Secret::CLAUDE_API_KEY, key, error), "a key is kept without remembering it");
            check(store.set_remembers(true, error) && store.remembers(), "remembering is switched on");
            check(file_text().contains("claude_api_key"), "switched on, the key in use is written");
        }
        {
            SecretStore store(path);
            check(store.remembers() && store.get(Secret::CLAUDE_API_KEY) == key, "the key is back after it was remembered again");
        }
        {
            //  A key in a file that says not to remember is not read.
            QFile::remove(path);
            {
                SecretStore store(path);
                store.set(Secret::CLAUDE_API_KEY, key, error);
            }
            QByteArray content = file_text();
            content.replace("\"remember\": true", "\"remember\": false");
            QFile file(path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                file.write(content);
            }
            file.close();
            SecretStore store(path);
            check(!store.remembers() && !store.has(Secret::CLAUDE_API_KEY), "a key in a file that says not to remember is not used");
        }
        QFile::remove(path);

        const QString settings_path = folder + "/Assistant-SelfTest-Settings.json";
        Settings settings;
        settings.chat_model = "claude-opus-5-5";
        settings.ask_at_usd = 2.5;
        settings.panel_width = 512;
        settings.api_workspace_id = "wrkspc_01SelfTest";
        settings.local_input_usd = 0.25;
        settings.service = AiService::OPENROUTER;
        settings.play_apart = true;
        settings.play_service = AiService::LOCAL;
        settings.openrouter_model.id = "openai/gpt-6.2-sol";
        settings.openrouter_model.name = "OpenAI: GPT-6.2 Sol";
        settings.openrouter_model.facts.input_usd = 2;
        settings.openrouter_model.facts.output_usd = 10;
        settings.openrouter_model.facts.max_output = 128000;
        settings.openrouter_model.facts.effort = true;
        settings.openai_model.id = "gpt-6-luna";
        settings.openai_play_model.id = "gpt-6.2-sol";
        check(settings.save(settings_path), "the settings are saved");
        Settings again;
        again.load(settings_path);
        check(
            again.chat_model == "claude-opus-5-5" && about_equal(again.ask_at_usd, 2.5) && again.panel_width == 512 &&
            again.chat_effort == Settings().chat_effort,
            "the settings are back after a new start"
        );
        check(
            again.api_workspace_id == "wrkspc_01SelfTest" && Settings().api_workspace_id.isEmpty(),
            "the workspace ID is back after a new start, and empty unless set"
        );
        check(
            about_equal(again.local_input_usd, 0.25) && again.local_output_usd < 0 && Settings().local_input_usd < 0,
            "the price of a local model is back after a new start, and not filled in unless it was"
        );
        check(
            again.service == AiService::OPENROUTER && again.play_apart && again.play_service == AiService::LOCAL &&
            Settings().service == AiService::CLAUDE && !Settings().play_apart,
            "who answers and who plays is back after a new start, and Claude unless it was chosen"
        );
        check(
            again.openrouter_model.id == "openai/gpt-6.2-sol" && again.openrouter_model.name == "OpenAI: GPT-6.2 Sol" &&
            about_equal(again.openrouter_model.facts.input_usd, 2) && about_equal(again.openrouter_model.facts.output_usd, 10) &&
            again.openrouter_model.facts.cache_read_usd < 0 && again.openrouter_model.facts.max_output == 128000 &&
            again.openrouter_model.facts.effort && again.openrouter_model.facts.pictures &&
            again.openrouter_play_model.id.isEmpty(),
            "the model at OpenRouter is back after a new start, with its price"
        );
        check(
            again.openai_model.id == "gpt-6-luna" && again.openai_play_model.id == "gpt-6.2-sol" &&
            Settings().openai_model.id == Models::OPENAI_DEFAULT && Settings().openai_play_model.id.isEmpty(),
            "the models at OpenAI are back after a new start, and one is chosen from the start"
        );
        {
            //  As an earlier build saved it.
            QFile file(settings_path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                file.write("{\"chat_model\": \"claude-opus-5-5\", \"ask_at_usd\": 3, \"use_local_model\": true, \"local_model\": \"qwen3-vl:8b\"}");
            }
            file.close();
            Settings older;
            older.load(settings_path);
            check(
                older.chat_model == Models::OPUS && about_equal(older.ask_at_usd, 3) && older.local_input_usd < 0,
                "a model chosen in an earlier build goes on as its version of now"
            );
            check(
                older.service == AiService::LOCAL && !older.play_apart,
                "a local model of an earlier build still answers"
            );
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                file.write("{\"use_local_model\": true, \"local_model\": \"\"}");
            }
            file.close();
            Settings unfinished;
            unfinished.load(settings_path);
            check(unfinished.service == AiService::CLAUDE, "one without a name never answered: Claude still does");
            //  And as a later build may save it.
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                file.write("{\"service\": \"later\", \"play_service\": \"another\"}");
            }
            file.close();
            Settings later;
            later.load(settings_path);
            const bool not_claude =
                later.service == AiService::NOT_KNOWN && later.play_apart && later.play_service == AiService::NOT_KNOWN;
            later.save(settings_path);
            if (file.open(QIODevice::ReadOnly)){
                const QJsonObject saved = QJsonDocument::fromJson(file.readAll()).object();
                check(
                    not_claude && saved.value("service").toString() == "later" && saved.value("play_service").toString() == "another",
                    "an AI that only a later build knows is not taken for Claude, and stays chosen for that build"
                );
            }
            file.close();
        }
        QFile::remove(settings_path);
    }

    //  The picture the chat gets when it looks at the game: the parts of the
    //  screen by name, and the right part of the frame in the picture. A
    //  frame whose left half is red and right half blue, and whose top is
    //  lighter than its bottom.
    {
        check(find_look_area("full") != nullptr && find_look_area("Top-Left") != nullptr, "the parts of the screen are found by name, in any case");
        check(find_look_area("middle") == nullptr && find_look_area("") == nullptr, "a name that is not one is not found");
        check(look_area_names().find("bottom-right") != std::string::npos, "the names of the parts are listed");
        check(look_picture(ImageViewRGB32(), *find_look_area("full"), 400).empty(), "no frame, no picture");

        ImageRGB32 frame(400, 200);
        for (size_t y = 0; y < 200; y++){
            for (size_t x = 0; x < 400; x++){
                const uint32_t red = x < 200 ? (y < 100 ? 255 : 150) : 0;
                const uint32_t blue = x < 200 ? 0 : (y < 100 ? 255 : 150);
                frame.pixel(x, y) = 0xff000000 | (red << 16) | blue;
            }
        }
        const auto look = [&](const char* name, int width, int& w, int& h){
            const std::string bytes = look_picture(frame, *find_look_area(name), width, &w, &h);
            return QImage::fromData(QByteArray(bytes.data(), (qsizetype)bytes.size()));
        };
        const auto near_colour = [](const QImage& image, int x, int y, int red, int blue){
            const QColor c = image.pixelColor(x, y);
            return std::abs(c.red() - red) < 24 && std::abs(c.blue() - blue) < 24 && c.green() < 24;
        };
        int w = 0;
        int h = 0;
        const std::string whole_bytes = look_picture(frame, *find_look_area("full"), 200, &w, &h);
        check(whole_bytes.size() > 3 && (unsigned char)whole_bytes[0] == 0xff && (unsigned char)whole_bytes[1] == 0xd8, "the picture is a JPEG");
        QImage whole = look("full", 200, w, h);
        check(w == 200 && h == 100 && whole.width() == 200 && whole.height() == 100, "the whole screen is as wide as asked, and as high as it is in proportion");
        check(near_colour(whole, 20, 20, 255, 0) && near_colour(whole, 180, 20, 0, 255) && near_colour(whole, 20, 80, 150, 0) && near_colour(whole, 180, 80, 0, 150), "the whole screen shows all four quarters where they are");
        QImage left = look("left", 200, w, h);
        check(w == 200 && h == 200 && left.width() == 200 && left.height() == 200, "a part of the screen comes at twice the detail, up to the size of the frame itself");
        check(near_colour(left, 20, 20, 255, 0) && near_colour(left, 180, 20, 255, 0) && near_colour(left, 20, 180, 150, 0) && near_colour(left, 180, 180, 150, 0), "the left half is the left half of the frame");
        QImage right = look("right", 200, w, h);
        check(near_colour(right, 20, 20, 0, 255) && near_colour(right, 180, 180, 0, 150), "the right half is the right half of the frame");
        QImage bottom_right = look("bottom-right", 200, w, h);
        check(w == 200 && h == 100 && near_colour(bottom_right, 100, 50, 0, 150) && near_colour(bottom_right, 5, 5, 0, 150), "the bottom right is a quarter of the frame");
        QImage top_left = look("top-left", 200, w, h);
        QImage top_right = look("top-right", 200, w, h);
        QImage bottom_left = look("bottom-left", 200, w, h);
        QImage top = look("top", 200, w, h);
        QImage bottom = look("bottom", 200, w, h);
        check(near_colour(top_left, 100, 50, 255, 0) && near_colour(top_right, 100, 50, 0, 255) && near_colour(bottom_left, 100, 50, 150, 0), "each quarter of the screen is where its name says");
        check(
            near_colour(top, 20, 20, 255, 0) && near_colour(top, 380, 20, 0, 255) &&
            near_colour(bottom, 20, 80, 150, 0) && near_colour(bottom, 380, 80, 0, 150),
            "the top and the bottom are the upper and the lower half"
        );
        QImage tiny = look("full", 4, w, h);
        check(w == 16 && h == 16 && !tiny.isNull(), "a picture is never smaller than 16 pixels");
        QImage wide = look("full", 4000, w, h);
        check(w == 400 && h == 200 && !wide.isNull(), "a picture is never larger than the frame");
    }

    //  The server that another AI program plays through (Assistant_McpServer.h):
    //  what it answers, and what it refuses. No network: the protocol and the
    //  HTTP side are checked as functions, the sockets by the test of the
    //  interface.
    {
        struct FakeMcpBackend : public McpBackend{
            int started = 0;
            std::string last_call;
            //  A call is held until "held" is called, not answered at once.
            bool hold = false;
            std::function<void(PlayResult)> held;
            PlayResult next;
            uint64_t number = 100;
            std::vector<uint64_t> given_up;

            virtual std::string server_name() const override{ return "check-server"; }
            virtual std::string server_version() const override{ return "9.9"; }
            virtual std::string instructions() const override{ return "Play well."; }
            virtual std::vector<PlayTool> tools() const override{
                return {
                    PlayTool{"look", "Looks at the screen.", R"({"type":"object","properties":{"area":{"type":"string"}}})", true},
                    PlayTool{"done", "Ends the session.", ""},
                };
            }
            virtual void initialized() override{ started++; }
            virtual void give_up(uint64_t call) override{ given_up.push_back(call); }
            virtual uint64_t call(
                const std::string& name, const std::string& arguments,
                std::function<void(PlayResult result)> done
            ) override{
                number++;
                last_call = name + " " + arguments;
                PlayResult made = next;
                if (made.text.empty()){
                    made.text = "did " + name;
                }
                if (hold){
                    held = std::move(done);
                    held_result = made;
                    return number;
                }
                done(std::move(made));
                return number;
            }
            PlayResult held_result;
        };
        struct Reply{
            bool got = false;
            int status = 0;
            QByteArray body;
            QJsonObject object() const{
                return QJsonDocument::fromJson(body).object();
            }
            QJsonArray array() const{
                return QJsonDocument::fromJson(body).array();
            }
        };

        FakeMcpBackend backend;
        McpProtocol protocol(backend);
        const auto send = [&](const char* body, const std::string& version = std::string()){
            const std::shared_ptr<Reply> reply = std::make_shared<Reply>();
            protocol.handle(QByteArray(body), version, [reply](McpReply answer){
                reply->got = true;
                reply->status = answer.status;
                reply->body = answer.body;
            });
            return reply;
        };
        const auto error_code = [](const Reply& reply){
            return reply.object().value("error").toObject().value("code").toInt();
        };

        //  The handshake.
        {
            const auto reply = send(
                R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"x","version":"1"}}})"
            );
            const QJsonObject init_result = reply->object().value("result").toObject();
            check(reply->got && reply->status == 200, "the server answers a handshake");
            check(
                init_result.value("protocolVersion").toString() == "2025-06-18" &&
                init_result.value("serverInfo").toObject().value("name").toString() == "check-server" &&
                init_result.value("serverInfo").toObject().value("version").toString() == "9.9" &&
                init_result.value("capabilities").toObject().contains("tools") &&
                init_result.value("instructions").toString() == "Play well." && backend.started == 1,
                "the handshake names the server, its tools and its instructions, and counts the client"
            );
            check(reply->object().value("id").toInt() == 1 && reply->object().value("jsonrpc").toString() == "2.0", "the answer carries the id of the request");

            const auto text_id = send(R"({"jsonrpc":"2.0","id":"abc","method":"ping"})");
            check(text_id->object().value("id").toString() == "abc" && text_id->object().contains("result"), "an id that is text is answered as text");

            const auto newer = send(R"({"jsonrpc":"2.0","id":2,"method":"initialize","params":{"protocolVersion":"2099-01-01"}})");
            check(
                newer->object().value("result").toObject().value("protocolVersion").toString() ==
                    QString::fromStdString(mcp_protocol_versions().back()),
                "a revision that is not known gets the newest one this server speaks"
            );
            const auto older = send(R"({"jsonrpc":"2.0","id":3,"method":"initialize","params":{"protocolVersion":"2024-11-05"}})");
            check(
                older->object().value("result").toObject().value("protocolVersion").toString() == "2024-11-05",
                "an older revision that is known is spoken as it is"
            );
            const auto none = send(R"({"jsonrpc":"2.0","id":4,"method":"initialize","params":{}})");
            check(error_code(*none) == -32602, "a handshake without a revision is refused");

            const auto notification = send(R"({"jsonrpc":"2.0","method":"notifications/initialized"})");
            check(notification->got && notification->status == 202 && notification->body.isEmpty(), "a notification gets 202 and no body");
            const auto answer_of_client = send(R"({"jsonrpc":"2.0","id":9,"result":{}})");
            check(answer_of_client->got && answer_of_client->status == 202, "an answer of the client (there is no request of the server to answer) is let go");
        }

        //  The tools.
        {
            const auto list = send(R"({"jsonrpc":"2.0","id":5,"method":"tools/list"})", "2025-06-18");
            const QJsonArray tools = list->object().value("result").toObject().value("tools").toArray();
            check(
                tools.size() == 2 && tools[0].toObject().value("name").toString() == "look" &&
                tools[1].toObject().value("name").toString() == "done",
                "the tools are listed, in order"
            );
            check(
                tools[0].toObject().value("annotations").toObject().value("readOnlyHint").toBool() &&
                !tools[1].toObject().contains("annotations"),
                "a tool that only looks says so"
            );
            check(
                tools[0].toObject().value("inputSchema").toObject().value("properties").toObject().contains("area") &&
                tools[0].toObject().value("description").toString() == "Looks at the screen.",
                "a tool has its schema and its description"
            );
            check(
                tools[1].toObject().value("inputSchema").toObject().value("type").toString() == "object",
                "a tool without a schema is given an empty object's"
            );

            backend.next = PlayResult();
            backend.next.image = std::string("\xff\xd8\xff\xe0", 4) + "jpeg-bytes";
            const auto looked = send(
                R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"look","arguments":{"area":"top"}}})",
                "2025-06-18"
            );
            const QJsonObject look_result = looked->object().value("result").toObject();
            const QJsonArray content = look_result.value("content").toArray();
            check(looked->status == 200 && backend.last_call == R"(look {"area":"top"})", "a call reaches the program with its arguments");
            check(
                content.size() == 2 && content[0].toObject().value("type").toString() == "text" &&
                content[0].toObject().value("text").toString() == "did look" && !look_result.value("isError").toBool(true),
                "the result of a call is its text"
            );
            const QByteArray picture = QByteArray::fromBase64(content[1].toObject().value("data").toString().toLatin1());
            check(
                content.size() == 2 && content[1].toObject().value("type").toString() == "image" &&
                content[1].toObject().value("mimeType").toString() == "image/jpeg" &&
                picture.startsWith("\xff\xd8\xff") && picture.endsWith("jpeg-bytes"),
                "a picture comes as an image, with its type, the bytes back as they were"
            );

            backend.next = PlayResult();
            backend.next.is_error = true;
            backend.next.text = "Not pressed.";
            backend.next.image = "not a picture at all";
            const auto failed_call = send(R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"done"}})");
            const QJsonObject failed_result = failed_call->object().value("result").toObject();
            check(
                backend.last_call == "done {}" && failed_result.value("isError").toBool(false) &&
                failed_result.value("content").toArray().size() == 1 &&
                failed_result.value("content").toArray()[0].toObject().value("text").toString() == "Not pressed.",
                "a call without arguments gets an empty object, an error is flagged, bytes that are no picture are not sent as one"
            );
            backend.next = PlayResult();

            const std::string before = backend.last_call;
            const auto unknown = send(R"({"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"launch_missiles"}})");
            check(error_code(*unknown) == -32602 && backend.last_call == before, "a tool that does not exist is refused and not called");
            const auto no_name = send(R"({"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"arguments":{}}})");
            check(error_code(*no_name) == -32602 && backend.last_call == before, "a call without a name is refused");
            const auto array_arguments = send(R"({"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"look","arguments":[1]}})");
            check(error_code(*array_arguments) == -32602 && backend.last_call == before, "arguments that are not an object are refused");

            //  A call takes as long as the program takes: the answer comes later.
            backend.hold = true;
            const auto slow = send(R"({"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"look"}})");
            check(!slow->got && backend.held, "a call that takes time has no answer yet");
            PlayResult late = backend.held_result;
            late.text = "late but there";
            backend.held(late);
            check(slow->got && slow->status == 200 && slow->object().value("id").toInt() == 10, "the answer comes when the program has it");

            //  A call that is cancelled: the program hears which.
            const std::vector<McpRunningCall> running = protocol.handle(
                R"({"jsonrpc":"2.0","id":"q","method":"tools/call","params":{"name":"look","_meta":{"progressToken":7}}})",
                "2025-06-18", [](McpReply){}
            );
            check(
                running.size() == 1 && running[0].number == backend.number && running[0].progress_token.toInt() == 7,
                "a call that runs on is told, with what the client wants to hear of it by"
            );
            const auto other = send(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"r"}})");
            const auto over = send(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":10}})");
            const auto nothing = send(R"({"jsonrpc":"2.0","method":"notifications/cancelled"})");
            check(
                other->status == 202 && over->status == 202 && nothing->status == 202 && backend.given_up.empty(),
                "cancelling what does not run, or is over, does nothing"
            );
            const auto cancelled = send(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":"q","reason":"too long"}})");
            check(
                cancelled->status == 202 && backend.given_up == std::vector<uint64_t>{backend.number} &&
                !protocol.awaited(backend.number),
                "a call that the client cancels is given up, and nobody waits for it any more"
            );
            backend.held(backend.held_result);
            const std::function<void(PlayResult)> first_held = [&]{
                send(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"look"}})");
                return backend.held;
            }();
            send(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"look"}})");
            send(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":1}})");
            check(backend.given_up.size() == 1, "an id that two clients use at once cancels neither");
            first_held(backend.held_result);
            backend.held(backend.held_result);
            //  A client that went away while its call runs, and the next one, which
            //  counts from the same number.
            send(R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"look"}})");
            const std::function<void(PlayResult)> left_held = backend.held;
            const bool was_awaited = protocol.awaited(backend.number);
            protocol.forget(backend.number);
            send(R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"look"}})");
            send(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":2}})");
            check(
                was_awaited && !protocol.awaited(backend.number - 1) && backend.given_up.size() == 2 &&
                backend.given_up.back() == backend.number,
                "a client that starts again cancels its own call, not that of before"
            );
            left_held(backend.held_result);
            backend.held(backend.held_result);
            backend.hold = false;
            check(
                protocol.handle(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"look"}})", "", [](McpReply){}).empty(),
                "a call that is over at once does not run on"
            );
        }

        //  What is not a request it can serve.
        {
            const auto unknown_method = send(R"({"jsonrpc":"2.0","id":11,"method":"resources/list"})");
            check(unknown_method->status == 200 && error_code(*unknown_method) == -32601, "a method it does not have is not found");
            const auto discover = send(R"({"jsonrpc":"2.0","id":12,"method":"server/discover"})", "2026-07-28");
            check(discover->status == 200 && error_code(*discover) == -32601, "a newer client that asks what the server is first is told it is not found, and goes on with the handshake");
            const auto ping = send(R"({"jsonrpc":"2.0","id":13,"method":"ping"})");
            check(ping->object().contains("result"), "a ping is answered");
            const auto not_json = send("this is not json");
            check(not_json->status == 400 && error_code(*not_json) == -32700, "a body that is not JSON is a bad request");
            const auto number = send("5");
            check(number->status == 400, "JSON that is no message is a bad request");
            const auto not_object = send(R"([5])");
            check(not_object->status == 400 && !not_object->array().isEmpty() &&
                not_object->array()[0].toObject().value("error").toObject().value("code").toInt() == -32600,
                "a batch with something in it that is no message is told so");
            const auto future = send(R"({"jsonrpc":"2.0","id":14,"method":"tools/list"})", "1999-01-01");
            check(future->status == 400, "a revision in the header that is not known is refused once the handshake is past");
            const auto handshake_under_future = send(R"({"jsonrpc":"2.0","id":15,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})", "1999-01-01");
            check(handshake_under_future->status == 200 && handshake_under_future->object().contains("result"), "but the handshake itself is answered");
            const auto no_method = send(R"({"jsonrpc":"2.0","id":16})");
            check(no_method->status == 400, "a message without a method is a bad request");
        }

        //  A batch (revisions before 2025-06-18).
        {
            const auto batch = send(
                R"([{"jsonrpc":"2.0","id":20,"method":"ping"},{"jsonrpc":"2.0","method":"notifications/initialized"},{"jsonrpc":"2.0","id":21,"method":"tools/list"}])"
            );
            const QJsonArray answers = batch->array();
            check(batch->status == 200 && answers.size() == 2 && answers[0].toObject().value("id").toInt() == 20 && answers[1].toObject().value("id").toInt() == 21, "a batch is answered in one: one answer for each request, none for a notification");
            const auto only_notes = send(R"([{"jsonrpc":"2.0","method":"notifications/initialized"}])");
            check(only_notes->status == 202 && only_notes->body.isEmpty(), "a batch of notifications gets 202");
            const auto empty = send("[]");
            check(empty->status == 400, "an empty batch is a bad request");
            backend.hold = true;
            const auto held_batch = send(
                R"([{"jsonrpc":"2.0","id":22,"method":"ping"},{"jsonrpc":"2.0","id":23,"method":"tools/call","params":{"name":"look"}}])"
            );
            check(!held_batch->got, "a batch waits for its slowest call");
            backend.held(backend.held_result);
            check(held_batch->got && held_batch->array().size() == 2, "and goes out once all its answers are there");
            backend.hold = false;
        }

        //  The pictures' types.
        check(mcp_image_mime(std::string("\x89PNG\r\n\x1a\n") + "rest") == "image/png", "a PNG is told by its signature");
        check(mcp_image_mime(std::string("\xff\xd8\xff\xdb", 4)) == "image/jpeg", "a JPEG is told by its signature");
        check(mcp_image_mime("GIF89a....").empty() && mcp_image_mime("").empty() && mcp_image_mime("\xff\xd8").empty(), "bytes that are neither are no picture");
    }

    //  The HTTP side: what is read off the socket, and what is refused.
    {
        const auto parse = [](const QByteArray& raw, McpHttpRequest& request, bool& wants_continue, QByteArray& left){
            left = raw;
            return parse_mcp_http_request(left, request, wants_continue);
        };
        McpHttpRequest request;
        bool wants_continue = false;
        QByteArray left;

        check(
            parse("POST /mcp HTTP/1.1\r\nHOST: 127.0.0.1:1\r\nContent-Length: 2\r\nAuthorization: Bearer t\r\n\r\n{}", request, wants_continue, left) == McpHttpParse::COMPLETE &&
            request.method == "POST" && request.target == "/mcp" && request.body == "{}" &&
            request.header("host") == "127.0.0.1:1" && request.header("authorization") == "Bearer t" && left.isEmpty(),
            "a request is read: its method, target, headers (in any case) and body, and its bytes are taken"
        );
        const QByteArray two = "POST /mcp HTTP/1.1\r\nContent-Length: 1\r\n\r\nAPOST /mcp HTTP/1.1\r\nContent-Length: 1\r\n\r\nB";
        McpHttpRequest second;
        check(
            parse(two, request, wants_continue, left) == McpHttpParse::COMPLETE && request.body == "A" &&
            parse_mcp_http_request(left, second, wants_continue) == McpHttpParse::COMPLETE && second.body == "B" && left.isEmpty(),
            "two requests that came together are read one after the other"
        );
        check(parse("POST /mcp HTTP/1.1\r\nContent-Le", request, wants_continue, left) == McpHttpParse::INCOMPLETE, "headers that are not all there are waited for");
        check(
            parse("POST /mcp HTTP/1.1\r\nContent-Length: 5\r\n\r\nab", request, wants_continue, left) == McpHttpParse::INCOMPLETE &&
            left.endsWith("ab") && !wants_continue,
            "a body that is not all there is waited for, and nothing is taken"
        );
        check(
            parse("POST /mcp HTTP/1.1\r\nContent-Length: 5\r\nExpect: 100-continue\r\n\r\n", request, wants_continue, left) == McpHttpParse::INCOMPLETE &&
            wants_continue,
            "a client that waits for 100 Continue is told to go on"
        );
        check(parse("POST /mcp HTTP/1.1\r\n\r\n", request, wants_continue, left) == McpHttpParse::COMPLETE && request.body.isEmpty(), "no length is no body");
        check(parse("GARBAGE\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "something that is no request line is bad");
        check(parse("post /mcp HTTP/1.1\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "a method in lower case is bad");
        check(parse("POST /mcp HTTP/2.0\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "a version that is not HTTP/1.x is bad");
        check(parse("POST /mcp HTTP/1.1\r\nNoColonHere\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "a header without a colon is bad");
        check(parse("POST /mcp HTTP/1.1\r\nHost : x\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "a space in front of a colon is bad");
        check(parse("POST /mcp HTTP/1.1\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab", request, wants_continue, left) == McpHttpParse::BAD, "two lengths are bad: two readers could read them differently");
        check(parse("POST /mcp HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "two hosts are bad");
        check(parse("POST /mcp HTTP/1.1\r\nAuthorization: Bearer a\r\nAuthorization: Bearer b\r\n\r\n", request, wants_continue, left) == McpHttpParse::BAD, "two authorizations are bad");
        check(
            parse("POST /mcp HTTP/1.1\r\nAccept: a\r\nAccept: b\r\n\r\n", request, wants_continue, left) == McpHttpParse::COMPLETE &&
            request.header("accept") == "a, b",
            "another header that is said twice is joined"
        );
        for (const char* length : {"-1", "abc", "+5", "1x", ""}){
            const QByteArray raw = QByteArray("POST /mcp HTTP/1.1\r\nContent-Length: ") + length + "\r\n\r\n";
            check(parse(raw, request, wants_continue, left) == McpHttpParse::BAD, (std::string("a length of \"") + length + "\" is bad").c_str());
        }
        check(parse("POST /mcp HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n", request, wants_continue, left) == McpHttpParse::LENGTH_REQUIRED, "a body without a length (chunked) is told to have one");
        check(parse("POST /mcp HTTP/1.1\r\nContent-Length: 99999999\r\n\r\n", request, wants_continue, left) == McpHttpParse::BODY_TOO_LARGE, "a body that is too large is refused before it is read");
        check(parse("POST /mcp HTTP/1.1\r\nX: " + QByteArray(20000, 'a'), request, wants_continue, left) == McpHttpParse::HEADERS_TOO_LARGE, "headers that never end are cut off");

        //  What may be served.
        const std::string token = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        const int port = 4321;
        const auto make = [&](const char* method, const char* target, const QByteArray& host, const QByteArray& authorization){
            McpHttpRequest made;
            made.method = method;
            made.target = target;
            if (!host.isNull()){
                made.headers["host"] = host;
            }
            if (!authorization.isNull()){
                made.headers["authorization"] = authorization;
            }
            return made;
        };
        const QByteArray good_host = "127.0.0.1:4321";
        const QByteArray good_auth = "Bearer " + QByteArray::fromStdString(token);
        check(check_mcp_request(make("POST", "/mcp", good_host, good_auth), port, token) == 0, "a request with the right host and token is served");
        check(check_mcp_request(make("POST", "/mcp", "localhost:4321", good_auth), port, token) == 0, "localhost is this computer");
        check(check_mcp_request(make("POST", "/mcp", "LocalHost:4321", good_auth), port, token) == 0, "in any case");
        check(check_mcp_request(make("POST", "/mcp", "[::1]:4321", good_auth), port, token) == 0, "so is [::1]");
        check(check_mcp_request(make("POST", "/mcp", good_host, "bearer " + QByteArray::fromStdString(token)), port, token) == 0, "the scheme of the token may be in lower case");
        check(check_mcp_request(make("POST", "/mcp", QByteArray(), good_auth), port, token) == 400, "no host is a bad request");
        check(check_mcp_request(make("POST", "/mcp", "evil.example:4321", good_auth), port, token) == 403, "another host is refused, even with the right token (a web page that points its own name at this port)");
        check(check_mcp_request(make("POST", "/mcp", "127.0.0.1:4322", good_auth), port, token) == 403, "another port is another host");
        check(check_mcp_request(make("POST", "/mcp", "127.0.0.1", good_auth), port, token) == 403, "no port is another host");
        check(check_mcp_request(make("POST", "/mcp", "127.0.0.1.evil.example:4321", good_auth), port, token) == 403, "a host that only begins like this computer's is refused");
        {
            McpHttpRequest from_page = make("POST", "/mcp", good_host, good_auth);
            from_page.headers["origin"] = "https://evil.example";
            check(check_mcp_request(from_page, port, token) == 403, "a request that a web page sends is refused (its origin)");
            from_page.headers["origin"] = "null";
            check(check_mcp_request(from_page, port, token) == 403, "also from a page with no origin of its own");
            from_page.headers["origin"] = "http://127.0.0.1:4321";
            check(check_mcp_request(from_page, port, token) == 0, "a page of this very server is no stranger");
        }
        check(check_mcp_request(make("POST", "/mcp", good_host, QByteArray()), port, token) == 401, "no token is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Bearer wrong"), port, token) == 401, "a wrong token is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, good_auth + "x"), port, token) == 401, "a token with something after it is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, good_auth.left(good_auth.size() - 1)), port, token) == 401, "a token that lacks its last character is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Basic " + QByteArray::fromStdString(token)), port, token) == 401, "another scheme is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Bearer "), port, token) == 401, "an empty token is refused");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Bearer x"), port, std::string()) == 401, "a server that has no token serves nobody");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Bearer "), port, std::string()) == 401, "not even an empty one");
        check(check_mcp_request(make("POST", "/mcp", good_host, "Bearer  "), port, std::string()) == 401, "nor one that is only spaces: an empty token is no token");
        check(check_mcp_request(make("POST", "/other", good_host, good_auth), port, token) == 404, "another path is not found");
        check(check_mcp_request(make("POST", "/mcp?x=1", good_host, good_auth), port, token) == 404, "the path is exact");
        check(check_mcp_request(make("POST", "/mcp/", good_host, good_auth), port, token) == 404, "also with a slash after it");
        check(check_mcp_request(make("GET", "/mcp", good_host, good_auth), port, token) == 405, "a GET is not allowed (the server has nothing to say of its own)");
        check(check_mcp_request(make("DELETE", "/mcp", good_host, good_auth), port, token) == 405, "a DELETE is not allowed (there are no sessions)");
        check(check_mcp_request(make("POST", "/other", good_host, "Bearer wrong"), port, token) == 401, "a stranger is told nothing of what is there: 401 before 404");
        check(check_mcp_request(make("GET", "/mcp", good_host, QByteArray()), port, token) == 401, "a stranger is told nothing of the method either");

        const QByteArray ok = mcp_http_response(200, "{}", false);
        check(ok.startsWith("HTTP/1.1 200 OK\r\n") && ok.contains("Content-Length: 2\r\n") && ok.contains("Connection: close\r\n") && ok.endsWith("\r\n\r\n{}") && ok.contains("Content-Type: application/json\r\n"), "a response is a response");
        check(mcp_http_response(401, "", true).contains("WWW-Authenticate: Bearer\r\n") && mcp_http_response(401, "", true).contains("Connection: keep-alive\r\n"), "a 401 says what is wanted");
        check(mcp_http_response(405, "", false).contains("Allow: POST\r\n"), "a 405 says what is allowed");
        check(!mcp_http_response(202, "", false).contains("Content-Type: "), "a 202 has no type: it has no body");
        check(mcp_http_response(202, "", false).contains("Content-Length: 0\r\n"), "but it has a length");

        //  An answer that takes long: a stream of events.
        const QByteArray head = mcp_stream_head();
        check(
            head.startsWith("HTTP/1.1 200 OK\r\n") && head.contains("Content-Type: text/event-stream\r\n") &&
            head.contains("Connection: close\r\n") && !head.contains("Content-Length") && head.endsWith("\r\n\r\n"),
            "a stream begins as one, without a length"
        );
        check(mcp_stream_event("{\"a\":1}") == "event: message\ndata: {\"a\":1}\n\n", "an event is a line of JSON");
        const std::vector<McpRunningCall> asked = {
            McpRunningCall{1, QJsonValue("t")}, McpRunningCall{2, QJsonValue(QJsonValue::Null)}, McpRunningCall{3, QJsonValue(5)}
        };
        const QByteArray events = mcp_progress_events(asked, 4);
        check(
            events.count("event: message\n") == 2 && events.count("\"method\":\"notifications/progress\"") == 2 &&
            events.count("\"progress\":4") == 2 && events.contains("\"progressToken\":\"t\"") &&
            events.contains("\"progressToken\":5"),
            "each call that asked for it is told of, by its own token"
        );
        check(
            mcp_progress_events({McpRunningCall{2, QJsonValue(QJsonValue::Null)}}, 1) == ": still running\n\n",
            "a call that did not ask gets a comment, which a client skips"
        );
    }

    //  The token of the server and the file that says how to use it.
    {
        const QString token_file = folder + "/AIPlaysAll-Mcp-Token.json";
        QFile::remove(token_file);
        const std::string folder_path = (folder + "/").toStdString();
        const auto is_hex = [](const std::string& text){
            if (text.size() != 64){
                return false;
            }
            for (char c : text){
                if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))){
                    return false;
                }
            }
            return true;
        };
        std::string error;
        const std::string first = mcp_token(folder_path, false, error);
        check(is_hex(first) && error.empty(), "a token is made: 32 bytes, as 64 hex digits");
        check(mcp_token(folder_path, false, error) == first, "it is kept: the same at the next start");
        QByteArray content;
        {
            QFile file(token_file);
            if (file.open(QIODevice::ReadOnly)){
                content = file.readAll();
            }
        }
        check(!content.isEmpty() && !content.contains(QByteArray::fromStdString(first)), "the file of the token does not show it");
        const std::string renewed = mcp_token(folder_path, true, error);
        check(is_hex(renewed) && renewed != first, "a new one is a different one");
        check(mcp_token(folder_path, false, error) == renewed, "and it is the one that is kept from then on");
        {
            SecretStore store(token_file);
            QString store_error;
            check(store.set(Secret::MCP_TOKEN, "short", store_error), "a short token is written into the file");
            check(!store.has(Secret::CLAUDE_API_KEY) && !store.has(Secret::GITHUB_TOKEN) && !store.has(Secret::MOBILE_TOKEN), "the token is not any of the other keys");
        }
        const std::string replaced = mcp_token(folder_path, false, error);
        check(is_hex(replaced) && replaced != "short", "a token that is not what this makes is not trusted: a new one is made");
        check(is_hex(mcp_token(folder_path, true, error)) && mcp_token(folder_path, true, error) != mcp_token(folder_path, true, error), "tokens do not repeat");

        //  A folder that cannot be written: the token holds for the run, and
        //  says so.
        const QString not_a_folder = folder + "/Assistant-SelfTest-NotAFolder";
        {
            QFile file(not_a_folder);
            if (file.open(QIODevice::WriteOnly)){
                file.write("a file where a folder should be");
            }
        }
        std::string unwritable_error;
        const std::string unwritable = mcp_token((not_a_folder + "/inside/").toStdString(), false, unwritable_error);
        check(is_hex(unwritable) && !unwritable_error.empty(), "when the file cannot be written the token is still made, and the error says so");

        //  The file that tells how to connect.
        const std::string text = mcp_connect_text(4321, first);
        check(
            text.find("claude mcp add --scope user --transport http aiplaysall http://127.0.0.1:4321/mcp --header \"Authorization: Bearer " + first + "\"") != std::string::npos,
            "the file tells the command that adds the server to Claude Code, for every folder"
        );
        check(
            text.find("   claude mcp remove --scope user aiplaysall\r\n") != std::string::npos,
            "and the one that takes it out of there"
        );
        check(
            text.find(
                "   [mcp_servers.aiplaysall]\r\n"
                "   url = \"http://127.0.0.1:4321/mcp\"\r\n"
                "   http_headers = { \"Authorization\" = \"Bearer " + first + "\" }\r\n"
                "   tool_timeout_sec = 1800\r\n"
            ) != std::string::npos,
            "the lines for Codex, with the time a battle can take"
        );
        check(
            text.find("agy mcp add --type http -H \"Authorization: Bearer " + first + "\" aiplaysall http://127.0.0.1:4321/mcp\r\n") != std::string::npos,
            "the command for Antigravity"
        );
        check(
            text.find("Address:  http://127.0.0.1:4321/mcp\r\n") != std::string::npos &&
            text.find("Header:   Authorization: Bearer " + first + "\r\n") != std::string::npos,
            "what any other AI program asks for"
        );
        check(text.find("\r\n") != std::string::npos && text.find("Port 4321") != std::string::npos, "with the line ends of Windows, and the port");
        std::string write_error;
        const std::string written = write_mcp_connect_file(folder_path, 4321, first, write_error);
        QByteArray read_back;
        {
            QFile file(QString::fromStdString(written));
            if (file.open(QIODevice::ReadOnly)){
                read_back = file.readAll();
            }
        }
        check(!written.empty() && write_error.empty() && read_back.toStdString() == text, "the file is written, as it is");
        QFile::remove(QString::fromStdString(written));
        std::string no_error;
        check(write_mcp_connect_file((not_a_folder + "/inside/").toStdString(), 1, first, no_error).empty() && !no_error.empty(), "a file that cannot be written says so");
        QFile::remove(not_a_folder);
        QFile::remove(token_file);
    }

    //  The limits per day and per month (Assistant_Budget.h): the ledger on
    //  disk, the refusal, and the client that keeps to it.
    {
        const QString path = folder + "/Assistant-SelfTest-Spending.json";
        QFile::remove(path);
        const QDate day(2026, 11, 28);
        {
            SpendLedger ledger(path);
            check(ledger.day(day) == 0 && ledger.month(day) == 0, "nothing spent without a ledger");
            ledger.add(day, 0.25);
            ledger.add(day, 0.5);
            ledger.add(QDate(2026, 11, 2), 1.0);
            ledger.add(QDate(2026, 10, 31), 4.0);
            ledger.add(day, -3.0);
            check(about_equal(ledger.day(day), 0.75), "what a day cost is added up");
            check(about_equal(ledger.month(day), 1.75), "a month is its own days only");
        }
        {
            SpendLedger again(path);
            check(about_equal(again.day(day), 0.75) && about_equal(again.month(QDate(2026, 10, 31)), 4.0), "the ledger is back after a new start");
            again.add(QDate(2028, 6, 1), 0.1);
        }
        {
            SpendLedger later(path);
            check(later.day(day) == 0 && about_equal(later.day(QDate(2028, 6, 1)), 0.1), "old days are dropped");
        }
        QFile::remove(path);

        check(budget_refusal(0.99, 5, 1, 0).isEmpty(), "under the limit of the day: allowed");
        check(!budget_refusal(1.0, 5, 1, 0).isEmpty(), "at the limit of the day: refused");
        check(!budget_refusal(0, 20, 0, 20).isEmpty() && budget_refusal(0, 19.5, 0, 20).isEmpty(), "the limit of the month");
        check(budget_refusal(500, 5000, 0, 0).isEmpty(), "0 is no limit");

        TestBackend backend;
        std::unique_ptr<HttpTransport> transport = backend.make_transport();
        ClaudeClient client(*transport, []{
            return QString("sk-ant-test-0123456789");
        });
        client.set_retry_scale(0);
        double spent = 0;
        QString refusal;
        client.set_spending(
            [&refusal]{
                return refusal;
            },
            [&spent](const Usage& used){
                spent += used.cost_usd;
            }
        );
        const auto ask = [&](ClaudeReply& reply){
            QEventLoop loop;
            bool done = false;
            ClaudeRequest request;
            request.model = "claude-sonnet-5-5";
            request.messages = QJsonArray{QJsonObject{{"role", "user"}, {"content", "Hello"}}};
            std::shared_ptr<HttpCall> call = client.send(request, ClaudeEvents(), [&](const ClaudeReply& answer){
                reply = answer;
                done = true;
                loop.quit();
            });
            QTimer::singleShot(10000, &loop, &QEventLoop::quit);
            if (!done){
                loop.exec();
            }
            return done;
        };
        backend.claude_says("Hello.");
        ClaudeReply reply;
        check(ask(reply) && reply.ok && spent > 0 && about_equal(spent, reply.usage.cost_usd), "what a request cost is told to the ledger");
        refusal = "The limit of the day is reached.";
        const int before = backend.requests_to_claude();
        check(
            ask(reply) && !reply.ok && reply.error_type == "budget" && reply.error_message == refusal &&
            backend.requests_to_claude() == before,
            "over the limit, nothing is sent and the reason is given"
        );
    }

    //  Claude's watch (Assistant_Watch.h): the request and the answer.
    {
        const QByteArray jpeg("\xff\xd8\xff\xe0 picture", 12);
        const ClaudeRequest request = watch_request(jpeg, "Shiny Hunt");
        const QJsonArray content = request.messages.at(0).toObject().value("content").toArray();
        check(
            request.model.contains("haiku") && request.max_tokens <= 1000 && content.size() == 2 &&
            content.at(0).toObject().value("source").toObject().value("media_type").toString() == "image/jpeg" &&
            content.at(1).toObject().value("text").toString().contains("Shiny Hunt"),
            "a look of the watch: Haiku, the picture and the program's name"
        );
        check(parse_watch_answer(R"({"state": "game", "what": "A battle."})").state == WatchState::GAME, "the watch reads \"game\"");
        const WatchVerdict home = parse_watch_answer("Here:\n```json\n{\"state\": \"HOME\", \"what\": \"The HOME menu.\"}\n```");
        check(home.state == WatchState::HOME && home.what == "The HOME menu.", "the watch reads an answer in a code block");
        check(parse_watch_answer(R"({"state":"no_signal"})").state == WatchState::NO_SIGNAL, "the watch reads \"no_signal\"");
        check(parse_watch_answer(R"({"state":"error"})").state == WatchState::ERROR_MESSAGE, "the watch reads \"error\"");
        check(parse_watch_answer("I think it is fine.").state == WatchState::UNKNOWN, "an answer without JSON is not a verdict");
        check(parse_watch_answer(R"({"state":"maybe"})").state == WatchState::UNKNOWN, "an unknown state is not a verdict");
    }

    return result;
}



}
}
}

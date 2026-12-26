/*  AIPlaysAll Assistant: Sign In with ChatGPT
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QLockFile>
#include <QStringList>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_Scrub.h"
#include "Assistant_BrowserLogin.h"
#include "Assistant_ChatGpt.h"
#include "Assistant_OpenAi.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const SIGN_IN_PAGE = "https://auth.openai.com/api/accounts/authorize";
const char* const TOKEN_URL = "https://auth.openai.com/api/accounts/oauth/token";
const char* const CONFIGURATION_URL = "https://auth.openai.com/.well-known/openid-configuration";
const char* const ISSUER = "https://auth.openai.com";
const char* const RESOURCE = "https://api.openai.com/v1";
//  Of a program that OpenAI does not know yet: it gives one of its own then.
const char* const NEW_CLIENT = "dynamic_agent_client";
//  Which lets a program use the plan.
const char* const PLAN_SCOPE = "chatgpt.tokens.use.direct";
//  (OpenAI wants this path to be the same each time. The port may differ.)
const char* const CALLBACK_PATH = "/auth/callback";

const int SIGN_IN_MS = 10 * 60 * 1000;
const int ANSWER_MS = 30000;
//  A token that ends within so many seconds is not used for a new request.
const qint64 ENDS_SOON = 120;
const int LOCK_WAIT_MS = 500;
const int LOCK_TRIES = 40;

//  The group that the tools are in.
const char* const TOOL_GROUP = "aiplaysall";


qint64 seconds_now(){
    return QDateTime::currentSecsSinceEpoch();
}

//  An error of OpenAI's sign-in: {"error":"invalid_grant"}, or an object with a
//  code in it.
QString sign_in_error_code(const QJsonObject& answer){
    const QJsonValue error = answer.value("error");
    return error.isObject() ? error.toObject().value("code").toString() : error.toString();
}
QString sign_in_error_text(const HttpResponse& response){
    if (response.status == 0 || !response.error.isEmpty()){
        return openai_error_text("network", response.error, QString());
    }
    const QJsonObject answer = QJsonDocument::fromJson(response.body).object();
    QString why = answer.value("error").toObject().value("message").toString();
    if (why.isEmpty()){
        why = answer.value("error_description").toString();
    }
    if (why.isEmpty()){
        why = sign_in_error_code(answer);
    }
    return tr_ui("OpenAI did not finish the sign-in: %1").arg(
        why.isEmpty() ? "HTTP " + QString::number(response.status) : why
    );
}

//  The tokens do not work any more, and only a new sign-in gives others.
bool has_ended(const HttpResponse& response){
    static const QStringList CODES{
        "invalid_grant", "invalid_refresh_token", "token_expired", "refresh_token_expired",
        "refresh_token_invalidated", "refresh_token_reused",
    };
    return response.status >= 400 && response.status < 500 &&
        CODES.contains(sign_in_error_code(QJsonDocument::fromJson(response.body).object()));
}

//  Nobody said no: it may work in a moment.
bool is_busy(const HttpResponse& response){
    return !response.error.isEmpty() || response.status == 0 || response.status == 408 || response.status == 429 ||
        response.status >= 500;
}

QString signed_out_text(){
    return tr_ui("You are not signed in with ChatGPT (any more). Sign in again in the settings of this panel, under \"AI services\".");
}

HttpRequest form_request(const QUrl& url, const std::vector<std::pair<QString, QString>>& fields){
    HttpRequest request;
    request.method = "POST";
    request.url = url;
    request.headers = {{"content-type", "application/x-www-form-urlencoded"}};
    request.idle_timeout_ms = ANSWER_MS;
    for (const auto& field : fields){
        if (!request.body.isEmpty()){
            request.body += '&';
        }
        request.body += QUrl::toPercentEncoding(field.first) + '=' + QUrl::toPercentEncoding(field.second);
    }
    return request;
}

//  What a token says of itself. It comes straight from OpenAI over a secure
//  connection, which stands for the check of its signature (OpenID Connect Core,
//  3.1.3.7). For that of its time too: the clock of this computer may be off.
QJsonObject claims_of(const QString& token){
    const QList<QByteArray> parts = token.toLatin1().split('.');
    return parts.size() != 3 ? QJsonObject() : QJsonDocument::fromJson(
        QByteArray::fromBase64(parts[1], QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)
    ).object();
}

bool is_for(const QJsonValue& audience, const QString& client){
    return audience.isArray() ? audience.toArray().contains(client) : audience.toString() == client;
}

}


void ChatGptAccount::sign_out(){
    access.clear();
    refresh.clear();
    expires = 0;
}

ChatGptAccount ChatGptAccount::read(const QString& text){
    const QJsonObject object = QJsonDocument::fromJson(text.toUtf8()).object();
    ChatGptAccount account;
    account.host = object.value("host").toString();
    account.client = object.value("client").toString();
    account.user = object.value("user").toString();
    account.name = object.value("name").toString();
    account.access = object.value("access").toString();
    account.refresh = object.value("refresh").toString();
    account.expires = object.value("expires").toInteger();
    return account;
}

QString ChatGptAccount::text() const{
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {"host", host},
        {"client", client},
        {"user", user},
        {"name", name},
        {"access", access},
        {"refresh", refresh},
        {"expires", expires},
    }).toJson(QJsonDocument::Compact));
}

QString read_chatgpt_tokens(const QByteArray& body, qint64 now, const QByteArray* nonce, ChatGptAccount& account){
    const QString incomplete = tr_ui("OpenAI did not finish the sign-in: %1");
    const QJsonObject answer = QJsonDocument::fromJson(body).object();
    const QString access = answer.value("access_token").toString();
    const QString refresh = answer.value("refresh_token").toString();
    if (access.isEmpty() || (refresh.isEmpty() && account.refresh.isEmpty())){
        return incomplete.arg("its answer has no token");
    }
    const QString identity = answer.value("id_token").toString();
    const QJsonObject claims = claims_of(identity);
    if (nonce != nullptr || !identity.isEmpty()){
        const QString user = claims.value("sub").toString();
        if (
            claims.value("iss").toString() != QLatin1String(ISSUER) || !is_for(claims.value("aud"), account.client) ||
            user.isEmpty() ||
            (nonce != nullptr && claims.value("nonce").toString() != QString::fromLatin1(*nonce))
        ){
            return incomplete.arg("its answer is not about this sign-in");
        }
        if (!account.user.isEmpty() && user != account.user){
            return tr_ui("That is another ChatGPT account than the one of before. Click \"Another account\" to sign in with it.");
        }
        account.user = user;
        const QString email = claims.value("email").toString();
        const QString name = email.isEmpty() ? claims.value("name").toString() : email;
        if (!name.isEmpty()){
            account.name = name;
        }
    }
    const QString scope = answer.value("scope").toString();
    if (!scope.isEmpty() && !scope.split(' ').contains(QLatin1String(PLAN_SCOPE))){
        return tr_ui("OpenAI does not let AIPlaysAll use the plan of this account. It takes ChatGPT Plus or Pro.");
    }
    account.access = access;
    if (!refresh.isEmpty()){
        account.refresh = refresh;
    }
    account.expires = now + answer.value("expires_in").toInteger(3600);
    return QString();
}



//  Its models.

std::vector<ModelChoice> read_chatgpt_models(const QByteArray& body){
    std::vector<ModelChoice> models;
    for (const QJsonValue& value : QJsonDocument::fromJson(body).object().value("models").toArray()){
        const QJsonObject entry = value.toObject();
        const QString id = entry.value("slug").toString();
        if (id.isEmpty() || entry.value("visibility").toString() != "list"){
            continue;
        }
        ModelChoice model;
        model.id = id;
        model.name = entry.value("display_name").toString();
        if (model.name.isEmpty()){
            model.name = id;
        }
        model.facts.on_plan = true;
        model.facts.input_usd = 0;
        model.facts.output_usd = 0;
        model.facts.effort = true;
        const QJsonValue takes = entry.value("input_modalities");
        model.facts.pictures = !takes.isArray() || takes.toArray().contains("image");
        models.push_back(model);
    }
    return models;
}

std::shared_ptr<HttpCall> list_chatgpt_models(
    HttpTransport& transport, const QString& token,
    std::function<void(const std::vector<ModelChoice>& models, const QString& error, bool refused)> done
){
    HttpRequest request;
    request.url = QUrl(OPENAI_URL + QStringLiteral("/v1/models"));
    request.headers = openai_headers(token);
    request.idle_timeout_ms = ANSWER_MS;
    return transport.send(request, nullptr, [done](const HttpResponse& response){
        if (!response.ok()){
            const OpenAiError error = response.status == 0 || !response.error.isEmpty()
                ? OpenAiError{0, "network", response.error, QString()}
                : read_openai_error(response.status, response.body);
            done({}, chatgpt_error_text(error.type, error.message, error.code), response.status == 401);
            return;
        }
        const std::vector<ModelChoice> models = read_chatgpt_models(response.body);
        done(models, models.empty() ? tr_ui("OpenAI has no model for this account.") : QString(), false);
    });
}



//  A request.

QJsonObject chatgpt_request(const QJsonObject& body){
    QJsonObject request = openai_request(body);
    //  (It refuses a request that says how long the answer may be.)
    request.remove("max_output_tokens");
    const QJsonArray tools = request.value("tools").toArray();
    if (!tools.isEmpty()){
        request["tools"] = QJsonArray{QJsonObject{
            {"type", "namespace"},
            {"name", TOOL_GROUP},
            {"description", "What you can do in AIPlaysAll, the program that you are part of."},
            {"tools", tools},
        }};
    }
    //  Calls of a conversation that went on elsewhere until now.
    QJsonArray input;
    for (const QJsonValue& value : request.value("input").toArray()){
        QJsonObject item = value.toObject();
        if (item.value("type").toString() == "function_call" && item.value("namespace").toString().isEmpty()){
            item["namespace"] = TOOL_GROUP;
        }
        input.append(item);
    }
    request["input"] = input;
    return request;
}

QString chatgpt_error_text(const QString& type, const QString& message, const QString& code){
    if (code == "subscription_sharing_usage_limit_exceeded"){
        return tr_ui(
            "What your ChatGPT plan lets you use is used up for now. See ChatGPT, Settings, Usage for when there is "
            "more, or choose another AI under \"AI services\". (%1)"
        ).arg(message);
    }
    if (code == "subscription_sharing_user_not_eligible"){
        return tr_ui("Your ChatGPT plan cannot be used here: it takes ChatGPT Plus or Pro. (%1)").arg(message);
    }
    if (type == "authentication_error"){
        return tr_ui("OpenAI did not accept your sign-in with ChatGPT. Sign in again in the settings of this panel. (%1)").arg(message);
    }
    if (type == "billing_error"){
        return tr_ui("OpenAI does not let your ChatGPT plan pay for this. (%1)").arg(message);
    }
    if (type == "not_found_error"){
        return tr_ui("Your ChatGPT plan does not have this model. Choose another one. (%1)").arg(message);
    }
    if (type == "permission_error"){
        return tr_ui("OpenAI refused the request: your account may not do this, or it is not available in your country. (%1)").arg(message);
    }
    return openai_error_text(type, message, code);
}



//  Signing in.

struct ChatGptLogin::Shared{
    explicit Shared(HttpTransport& transport_)
        : transport(transport_)
    {}

    HttpTransport& transport;
    ChatGptAccount account;
    std::function<void(const ChatGptAccount& account, const QString& error)> done;
    //  Of this one time.
    QByteArray verifier;
    QByteArray state;
    QByteArray nonce;
    QString back;
    BrowserLogin browser;
    std::shared_ptr<HttpCall> call;

    //  Never from inside a handler of one of its own parts: "told" can end the
    //  signing in.
    static void finish(const std::weak_ptr<Shared>& weak, const QString& error){
        QTimer::singleShot(0, [weak, error]{
            if (const std::shared_ptr<Shared> shared = weak.lock()){
                if (const auto told = std::exchange(shared->done, nullptr)){
                    told(shared->account, error);
                }
            }
        });
    }

    //  The browser is back. What it shows then.
    static QString came_back(const std::weak_ptr<Shared>& weak, const QUrlQuery* brought){
        const QString not_done = tr_ui("The sign-in with ChatGPT was not completed.");
        const QString page = tr_ui("Not signed in. You can close this page and go back to AIPlaysAll.");
        const std::shared_ptr<Shared> shared = weak.lock();
        if (!shared || brought == nullptr){
            finish(weak, tr_ui("Your browser did not come back from ChatGPT in time."));
            return page;
        }
        const auto value = [&](const char* name){
            return brought->queryItemValue(QLatin1String(name), QUrl::FullyDecoded);
        };
        const QString code = value("code");
        const QString client = value("client_id");
        if (value("state") != QString::fromLatin1(shared->state)){
            //  (Any page can send a browser here.)
            return QString();
        }
        if (code.isEmpty()){
            const QString why = value("error");
            finish(weak, why.isEmpty() || why == "access_denied" ? not_done : not_done + " (" + why.left(200) + ")");
            return page;
        }
        if (shared->account.client.isEmpty() ? client.isEmpty() : !client.isEmpty() && client != shared->account.client){
            finish(weak, not_done + " (client_id)");
            return page;
        }
        if (shared->account.client.isEmpty()){
            shared->account.client = client;
        }
        shared->call = shared->transport.send(
            form_request(QUrl(TOKEN_URL), {
                {"grant_type", "authorization_code"},
                {"client_id", shared->account.client},
                {"code", code},
                {"code_verifier", QString::fromLatin1(shared->verifier)},
                {"redirect_uri", shared->back},
                {"resource", RESOURCE},
            }),
            nullptr,
            [weak](const HttpResponse& response){
                const std::shared_ptr<Shared> self = weak.lock();
                if (!self){
                    return;
                }
                finish(weak, response.ok()
                    ? read_chatgpt_tokens(response.body, seconds_now(), &self->nonce, self->account)
                    : sign_in_error_text(response)
                );
            }
        );
        return tr_ui("Go back to AIPlaysAll: it finishes signing in. You can close this page.");
    }
};

ChatGptLogin::ChatGptLogin(
    HttpTransport& transport, const ChatGptAccount& before,
    std::function<void(const ChatGptAccount& account, const QString& error)> done
)
    : m_shared(std::make_shared<Shared>(transport))
{
    m_shared->account = before;
    m_shared->account.sign_out();
    if (m_shared->account.host.isEmpty()){
        m_shared->account.host = "urn:uuid:" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_shared->done = std::move(done);
}

ChatGptLogin::~ChatGptLogin(){
    m_shared->done = nullptr;
    if (m_shared->call){
        m_shared->call->abort();
    }
}

QUrl ChatGptLogin::start(){
    Shared& shared = *m_shared;
    shared.verifier = BrowserLogin::random_text();
    shared.state = BrowserLogin::random_text();
    shared.nonce = BrowserLogin::random_text();
    const std::weak_ptr<Shared> weak = m_shared;
    if (!shared.browser.wait(CALLBACK_PATH, SIGN_IN_MS, [weak](const QUrlQuery* brought){
        return Shared::came_back(weak, brought);
    })){
        return QUrl();
    }
    shared.back = QString::fromLatin1(shared.browser.address());

    const bool is_new = shared.account.client.isEmpty();
    std::vector<std::pair<const char*, QString>> fields{
        {"client_id", is_new ? QString::fromLatin1(NEW_CLIENT) : shared.account.client},
        {"ext_agent_host_id", shared.account.host},
        {"response_type", "code"},
        {"redirect_uri", shared.back},
        {"scope", "openid profile email offline_access resource.invoke " + QString::fromLatin1(PLAN_SCOPE)},
        {"resource", RESOURCE},
        {"state", QString::fromLatin1(shared.state)},
        {"nonce", QString::fromLatin1(shared.nonce)},
        {"code_challenge", QString::fromLatin1(BrowserLogin::challenge_of(shared.verifier))},
        {"code_challenge_method", "S256"},
    };
    if (is_new){
        fields.emplace_back("agent_name_hint", "AIPlaysAll");
    }else if (shared.account.name.contains('@')){
        fields.emplace_back("login_hint", shared.account.name);
    }
    QByteArray page = SIGN_IN_PAGE;
    char before = '?';
    for (const auto& field : fields){
        page += before + QByteArray(field.first) + '=' + QUrl::toPercentEncoding(field.second);
        before = '&';
    }
    return QUrl::fromEncoded(page);
}



//  The tokens.

struct ChatGptTokens::Shared{
    using Done = ClaudeClient::TokenDone;

    Shared(HttpTransport& transport_, SecretStore& secrets_, const QString& lock_path)
        : transport(transport_)
        , secrets(secrets_)
        , lock(lock_path)
    {
        //  (Whoever has it longer than this is gone.)
        lock.setStaleLockTime(2 * ANSWER_MS);
    }

    HttpTransport& transport;
    SecretStore& secrets;
    QLockFile lock;
    bool busy = false;
    std::vector<std::pair<QString, Done>> waiting;
    std::shared_ptr<HttpCall> call;
    std::vector<std::shared_ptr<HttpCall>> leaving;
    std::function<void()> on_end;

    ChatGptAccount account() const{
        return ChatGptAccount::read(secrets.get(Secret::CHATGPT_ACCOUNT));
    }

    static bool good(const ChatGptAccount& account, const QString& refused){
        return account.signed_in() && account.access != refused && account.expires - seconds_now() > ENDS_SOON;
    }

    //  "error": why there is no other token than "now" has. That one is used as
    //  long as it lasts.
    void answer(const ChatGptAccount& now, const QString& error, bool may_pass){
        lock.unlock();
        call.reset();
        busy = false;
        const std::vector<std::pair<QString, Done>> all = std::exchange(waiting, {});
        const bool lasts = now.signed_in() && now.expires > seconds_now();
        for (const auto& one : all){
            if (lasts && one.first != now.access){
                one.second(now.access, QString(), false);
            }else{
                one.second(QString(), error, may_pass);
            }
        }
    }

    //  The next token.
    static void renew(const std::weak_ptr<Shared>& weak, int tries){
        const std::shared_ptr<Shared> self = weak.lock();
        if (!self){
            return;
        }
        if (!self->lock.tryLock(0) && tries < LOCK_TRIES){
            QTimer::singleShot(LOCK_WAIT_MS, [weak, tries]{
                renew(weak, tries + 1);
            });
            return;
        }
        //  The other one may have done it in the meantime.
        const ChatGptAccount kept = ChatGptAccount::read(self->secrets.in_file(Secret::CHATGPT_ACCOUNT));
        if (kept.signed_in() && kept.expires > self->account().expires){
            QString not_saved;
            self->secrets.set(Secret::CHATGPT_ACCOUNT, kept.text(), not_saved);
        }
        const ChatGptAccount now = self->account();
        const bool fresh = std::all_of(self->waiting.begin(), self->waiting.end(), [&](const auto& one){
            return good(now, one.first);
        });
        if (fresh || now.refresh.isEmpty()){
            self->answer(now, signed_out_text(), false);
            return;
        }
        self->call = self->transport.send(
            form_request(QUrl(TOKEN_URL), {
                {"grant_type", "refresh_token"},
                {"client_id", now.client},
                {"refresh_token", now.refresh},
                {"resource", RESOURCE},
            }),
            nullptr,
            [weak, now](const HttpResponse& response){
                const std::shared_ptr<Shared> shared = weak.lock();
                if (!shared){
                    return;
                }
                if (shared->account().refresh != now.refresh){
                    //  Signed out while it was asked, or in with another one.
                    shared->answer(shared->account(), signed_out_text(), false);
                    return;
                }
                ChatGptAccount next = now;
                QString error;
                if (response.ok()){
                    error = read_chatgpt_tokens(response.body, seconds_now(), nullptr, next);
                }else if (has_ended(response)){
                    next.sign_out();
                    error = signed_out_text();
                }else{
                    error = sign_in_error_text(response);
                }
                if (next.access != now.access){
                    //  (Not saved: it is there until the program closes.)
                    QString not_saved;
                    shared->secrets.set(Secret::CHATGPT_ACCOUNT, next.text(), not_saved);
                }
                shared->answer(next, error, is_busy(response));
                if (!next.signed_in() && shared->on_end){
                    shared->on_end();
                }
            }
        );
    }
};

ChatGptTokens::ChatGptTokens(HttpTransport& transport, SecretStore& secrets, const QString& lock_path)
    : m_shared(std::make_shared<Shared>(transport, secrets, lock_path))
{
    m_shared->on_end = [this]{
        if (on_end){
            on_end();
        }
    };
}

ChatGptTokens::~ChatGptTokens(){
    m_shared->on_end = nullptr;
    m_shared->waiting.clear();
    if (m_shared->call){
        m_shared->call->abort();
    }
    for (const std::shared_ptr<HttpCall>& call : m_shared->leaving){
        call->abort();
    }
}

ChatGptAccount ChatGptTokens::account() const{
    return m_shared->account();
}

bool ChatGptTokens::keep(const ChatGptAccount& account, QString& error){
    return m_shared->secrets.set(Secret::CHATGPT_ACCOUNT, account.text(), error);
}

void ChatGptTokens::get(const QString& refused, ClaudeClient::TokenDone done){
    const ChatGptAccount now = m_shared->account();
    if (!now.signed_in()){
        done(QString(), signed_out_text(), false);
        return;
    }
    if (Shared::good(now, refused)){
        done(now.access, QString(), false);
        return;
    }
    m_shared->waiting.emplace_back(refused, std::move(done));
    if (!m_shared->busy){
        m_shared->busy = true;
        Shared::renew(m_shared, 0);
    }
}

bool ChatGptTokens::sign_out(QString& error, std::function<void(bool confirmed)> done){
    ChatGptAccount account = m_shared->account();
    const QString client = account.client;
    const QString token = account.refresh.isEmpty() ? account.access : account.refresh;
    account.sign_out();
    const bool saved = m_shared->secrets.set(Secret::CHATGPT_ACCOUNT, account.text(), error);
    if (token.isEmpty()){
        done(true);
        return saved;
    }
    const std::weak_ptr<Shared> weak = m_shared;
    HttpRequest request;
    request.url = QUrl(CONFIGURATION_URL);
    request.idle_timeout_ms = ANSWER_MS;
    m_shared->leaving.push_back(m_shared->transport.send(request, nullptr, [weak, client, token, done](const HttpResponse& response){
        const std::shared_ptr<Shared> shared = weak.lock();
        const QUrl where(QJsonDocument::fromJson(response.body).object().value("revocation_endpoint").toString());
        if (!shared){
            return;
        }
        if (!response.ok() || where.scheme() != "https" || !where.host().endsWith(".openai.com")){
            done(false);
            return;
        }
        shared->leaving.push_back(shared->transport.send(
            form_request(where, {{"token", token}, {"token_type_hint", "refresh_token"}, {"client_id", client}}),
            nullptr,
            [done](const HttpResponse& answer){
                done(answer.ok());
            }
        ));
    }));
    return saved;
}



}
}
}

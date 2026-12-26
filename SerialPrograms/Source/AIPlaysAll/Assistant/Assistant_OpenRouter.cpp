/*  AIPlaysAll Assistant: OpenRouter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QDate>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>
#include <QTimer>
#include <QUrlQuery>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_BrowserLogin.h"
#include "Assistant_OpenRouter.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const SIGN_IN_PAGE = "https://openrouter.ai/auth";
//  How long the program waits for the browser.
const int SIGN_IN_MS = 10 * 60 * 1000;

//  What an answer of OpenRouter that is not a success says.
QString error_of(const HttpResponse& response){
    if (response.status == 0 || !response.error.isEmpty()){
        return openrouter_error_text("network", 0, response.error);
    }
    const QJsonObject error = QJsonDocument::fromJson(response.body).object().value("error").toObject();
    QString message = error.value("message").toString();
    if (message.isEmpty()){
        message = QString::fromUtf8(response.body.left(300)).simplified();
    }
    return openrouter_error_text(error.value("type").toString(), response.status, message);
}

HttpHeader bearer(const QString& key){
    return {"authorization", "Bearer " + key.toUtf8()};
}

//  "0.0000025" dollars for one token: 2.5 for a million. Negative: not said.
double per_million(const QJsonObject& pricing, const char* name){
    const QJsonValue value = pricing.value(QLatin1String(name));
    bool is_number = value.isDouble();
    const double usd = is_number ? value.toDouble() : value.toString().toDouble(&is_number);
    return is_number && usd >= 0 ? usd * 1000000.0 : -1;
}

//  "2.50", "0.075".
QString dollars(double usd){
    const QString cents = QString::number(usd, 'f', 2);
    const QString exact = QString::number(usd, 'g', 3);
    return usd > 0 && usd < 1 && exact.size() > cents.size() ? exact : cents;
}

bool is_picture(const QJsonValue& block){
    return block.toObject().value("type").toString() == "image";
}

}


bool is_claude_at_openrouter(const QString& model){
    //  ("~anthropic/claude-sonnet-latest": the newest of its line.)
    return model.startsWith("anthropic/") || model.startsWith("~anthropic/");
}


QString openrouter_error_text(const QString& type, int status, const QString& message){
    if (type == "network"){
        return tr_ui("No answer from OpenRouter (%1). Check the internet connection, then try again.").arg(message);
    }
    const QString lower = message.toLower();
    const QString said = message.isEmpty() ? "HTTP " + QString::number(status) : message;
    if (status == 401 || type == "authentication_error"){
        return tr_ui(
            "OpenRouter did not accept the key. Sign in again, or check the key in the settings of this panel. (%1)"
        ).arg(said);
    }
    if (status == 402 || type == "billing_error"){
        return tr_ui(
            "Your credit at OpenRouter is not enough for this request. Add credit there, or choose a cheaper "
            "model. (%1)"
        ).arg(said);
    }
    if (status == 429 || type == "rate_limit_error"){
        return lower.contains("per-day")
            ? tr_ui(
                "OpenRouter's free models are used up for today. Go on tomorrow, or choose a model with a price. "
                "(%1)"
            ).arg(said)
            : tr_ui("OpenRouter, or the maker of this AI, asks to slow down. Wait a little, then try again. (%1)").arg(said);
    }
    if (lower.contains("tool") && (lower.contains("support") || status == 404)){
        return tr_ui(
            "This AI cannot use tools at OpenRouter, and AIPlaysAll needs them (to press buttons, to look at the "
            "game, to read the log). Choose another model. (%1)"
        ).arg(said);
    }
    if (lower.contains("image") && (lower.contains("support") || status == 404)){
        return tr_ui(
            "This AI cannot see pictures at OpenRouter, and AI Plays and \"look at the game\" send it pictures of "
            "the game. Choose a model that sees them. (%1)"
        ).arg(said);
    }
    if (lower.contains("data policy") || lower.contains("privacy")){
        return tr_ui(
            "The privacy settings of your OpenRouter account leave no one who runs this AI. Change them there, or "
            "choose another model. (%1)"
        ).arg(said);
    }
    if (lower.contains("context") && (lower.contains("length") || lower.contains("exceed") || lower.contains("maximum"))){
        return tr_ui(
            "The conversation has become too large for this AI. Start a new one, or choose a model that takes in "
            "more. (%1)"
        ).arg(said);
    }
    if (status == 404 || type == "not_found_error"){
        return tr_ui("OpenRouter does not know this model, or nobody runs it any more. Choose another one. (%1)").arg(said);
    }
    if (status == 403 || type == "permission_error"){
        return tr_ui(
            "OpenRouter refused the request: the limit of this key is reached, or the maker of the AI does not "
            "allow it. (%1)"
        ).arg(said);
    }
    if (
        status == 408 || status == 502 || status == 503 || status == 504 || status == 529 ||
        type == "overloaded_error" || type == "timeout_error"
    ){
        return tr_ui("This AI is busy or out of order at the moment. Try again in a while, or choose another model. (%1)").arg(said);
    }
    return tr_ui("OpenRouter reported an error: %1").arg(said);
}


QJsonArray without_pictures(const QJsonArray& messages){
    const std::function<QJsonArray(const QJsonArray& blocks)> cleaned = [&](const QJsonArray& blocks){
        QJsonArray kept;
        for (const QJsonValue& item : blocks){
            QJsonObject block = item.toObject();
            if (is_picture(item)){
                kept.append(QJsonObject{{"type", "text"}, {"text", "(A picture that you cannot see.)"}});
            }else if (block.value("content").isArray()){
                block["content"] = cleaned(block.value("content").toArray());
                kept.append(block);
            }else{
                kept.append(item);
            }
        }
        return kept;
    };
    return cleaned(messages);
}

QJsonArray pictures_after_results(const QJsonArray& messages){
    QJsonArray moved;
    for (const QJsonValue& value : messages){
        QJsonObject message = value.toObject();
        const QJsonArray content = message.value("content").toArray();
        QJsonArray blocks;
        QJsonArray pictures;
        int with_picture = 0;
        for (const QJsonValue& item : content){
            QJsonObject block = item.toObject();
            const QJsonArray inside = block.value("content").toArray();
            if (block.value("type").toString() != "tool_result" || std::none_of(inside.begin(), inside.end(), is_picture)){
                blocks.append(item);
                continue;
            }
            with_picture++;
            const QString place = with_picture == 1 ? QString() : " " + QString::number(with_picture);
            QJsonArray rest;
            pictures.append(QJsonObject{{"type", "text"}, {"text", "The picture" + place + " of the result of the tool:"}});
            for (const QJsonValue& part : inside){
                if (is_picture(part)){
                    pictures.append(part);
                }else{
                    rest.append(part);
                }
            }
            rest.append(QJsonObject{{"type", "text"}, {"text", "(Its picture" + place + " comes after the results.)"}});
            block["content"] = rest;
            blocks.append(block);
        }
        if (!pictures.isEmpty()){
            //  Behind the results: these have to come first in their message.
            qsizetype after = 0;
            for (qsizetype index = 0; index < blocks.size(); index++){
                if (blocks.at(index).toObject().value("type").toString() == "tool_result"){
                    after = index + 1;
                }
            }
            for (const QJsonValue& block : pictures){
                blocks.insert(after++, block);
            }
            message["content"] = blocks;
        }
        moved.append(message);
    }
    return moved;
}



std::vector<ModelChoice> read_openrouter_models(const QByteArray& body){
    std::vector<ModelChoice> models;
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    const QJsonArray data = QJsonDocument::fromJson(body).object().value("data").toArray();
    for (const QJsonValue& value : data){
        const QJsonObject object = value.toObject();
        ModelChoice model;
        model.id = object.value("id").toString();
        model.name = object.value("name").toString();
        const QJsonArray parameters = object.value("supported_parameters").toArray();
        if (model.id.isEmpty() || !parameters.contains("tools")){
            continue;
        }
        const QJsonArray paths = object.value("endpoints").toArray();
        if (!paths.isEmpty() && std::none_of(paths.begin(), paths.end(), [](const QJsonValue& path){
            return path.toString().endsWith("/messages");
        })){
            continue;
        }
        const QString last_day = object.value("expiration_date").toString().left(10);
        if (!last_day.isEmpty() && last_day < today){
            continue;
        }
        const QJsonObject pricing = object.value("pricing").toObject();
        model.facts.input_usd = per_million(pricing, "prompt");
        model.facts.output_usd = per_million(pricing, "completion");
        if (model.facts.input_usd < 0 || model.facts.output_usd < 0 || model.id == "openrouter/free"){
            //  Not one AI: OpenRouter picks another one for each request.
            continue;
        }
        model.facts.cache_read_usd = per_million(pricing, "input_cache_read");
        model.facts.cache_write_usd = per_million(pricing, "input_cache_write");
        model.facts.context = object.value("context_length").toInt();
        model.facts.max_output = object.value("top_provider").toObject().value("max_completion_tokens").toInt();
        model.facts.pictures = object.value("architecture").toObject().value("input_modalities").toArray().contains("image");
        const QJsonValue efforts = object.value("reasoning").toObject().value("supported_efforts");
        model.facts.effort =
            (parameters.contains("reasoning") || parameters.contains("reasoning_effort")) &&
            (!efforts.isArray() || (efforts.toArray().contains("low") && efforts.toArray().contains("high")));
        if (model.name.isEmpty()){
            model.name = model.id;
        }
        models.push_back(std::move(model));
    }
    std::stable_sort(models.begin(), models.end(), [](const ModelChoice& a, const ModelChoice& b){
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return models;
}

std::shared_ptr<HttpCall> list_openrouter_models(
    HttpTransport& transport,
    std::function<void(const std::vector<ModelChoice>& models, const QString& error)> done
){
    HttpRequest request;
    request.url = QUrl(OPENROUTER_URL + QStringLiteral("/v1/models"));
    request.idle_timeout_ms = 30000;
    return transport.send(request, nullptr, [done](const HttpResponse& response){
        if (!response.ok()){
            done({}, error_of(response));
            return;
        }
        const std::vector<ModelChoice> models = read_openrouter_models(response.body);
        done(models, models.empty() ? tr_ui("OpenRouter answered, but without a list of models.") : QString());
    });
}

//  In tokens. AI Plays starts its conversation over at 40,000.
const int SMALL_CONTEXT = 60000;

QString model_facts_text(const ModelFacts& facts){
    QStringList parts;
    if (facts.on_plan){
        parts.append(tr_ui("It counts toward your ChatGPT plan, and costs nothing on top of that."));
    }else if (facts.input_usd == 0 && facts.output_usd == 0){
        parts.append(tr_ui("Free, for a limited number of requests a day."));
    }else if (!facts.counted_like.isEmpty()){
        parts.append(
            tr_ui(
                "AIPlaysAll does not know its price: it is counted like %1, per million tokens $%2 read and $%3 written."
            ).arg(facts.counted_like, dollars(facts.input_usd), dollars(facts.output_usd))
        );
    }else if (facts.input_usd >= 0 && facts.output_usd >= 0){
        parts.append(
            tr_ui("Per million tokens: $%1 read, $%2 written.").arg(dollars(facts.input_usd), dollars(facts.output_usd))
        );
    }else{
        parts.append(tr_ui("Its price is not known here."));
    }
    if (!facts.pictures){
        parts.append(tr_ui("It does not see pictures: it can chat, not play."));
    }else if (facts.context > 0 || facts.input_usd >= 0){
        //  (Otherwise it is a name that OpenRouter does not list for us:
        //  nothing is known of it.)
        parts.append(tr_ui("It sees pictures."));
    }
    if (facts.context > 0 && facts.context < SMALL_CONTEXT){
        parts.append(tr_ui("It takes in little at once: too little for AI Plays or a long conversation."));
    }
    return parts.join(' ');
}


std::shared_ptr<HttpCall> check_openrouter_key(
    HttpTransport& transport, const QString& key,
    std::function<void(const OpenRouterKey& answer)> done
){
    HttpRequest request;
    request.url = QUrl(OPENROUTER_URL + QStringLiteral("/v1/key"));
    request.headers = {bearer(key)};
    request.idle_timeout_ms = 30000;
    return transport.send(request, nullptr, [done](const HttpResponse& response){
        OpenRouterKey answer;
        if (!response.ok()){
            answer.error = error_of(response);
            done(answer);
            return;
        }
        const QJsonObject data = QJsonDocument::fromJson(response.body).object().value("data").toObject();
        if (data.value("limit_remaining").isDouble()){
            answer.left_usd = std::max(0.0, data.value("limit_remaining").toDouble());
        }
        answer.free_only = data.value("is_free_tier").toBool();
        done(answer);
    });
}



//  Signing in.

struct OpenRouterLogin::Shared{
    explicit Shared(HttpTransport& transport_)
        : transport(transport_)
    {}

    HttpTransport& transport;
    std::function<void(const QString& key, const QString& error)> done;
    //  The secret of this one time.
    QByteArray verifier;
    BrowserLogin browser;
    std::shared_ptr<HttpCall> call;

    //  Never from inside a handler of one of its own parts: "told" can end the
    //  signing in.
    static void finish(const std::weak_ptr<Shared>& weak, const QString& key, const QString& error){
        QTimer::singleShot(0, [weak, key, error]{
            if (const std::shared_ptr<Shared> shared = weak.lock()){
                if (const auto told = std::exchange(shared->done, nullptr)){
                    told(key, error);
                }
            }
        });
    }

    //  The browser is back. What it shows then.
    static QString came_back(const std::weak_ptr<Shared>& weak, const QUrlQuery* brought){
        const std::shared_ptr<Shared> shared = weak.lock();
        const QString code = brought == nullptr ? QString() : brought->queryItemValue("code", QUrl::FullyDecoded);
        if (!shared || code.isEmpty()){
            finish(weak, QString(), tr_ui("OpenRouter gave no key: the sign-in was not completed."));
            return tr_ui("Not signed in. You can close this page and go back to AIPlaysAll.");
        }
        HttpRequest exchange;
        exchange.method = "POST";
        exchange.url = QUrl(OPENROUTER_URL + QStringLiteral("/v1/auth/keys"));
        exchange.headers = {{"content-type", "application/json"}};
        exchange.idle_timeout_ms = 30000;
        exchange.body = QJsonDocument(QJsonObject{
            {"code", code},
            {"code_verifier", QString::fromLatin1(shared->verifier)},
            {"code_challenge_method", "S256"},
        }).toJson(QJsonDocument::Compact);
        shared->call = shared->transport.send(exchange, nullptr, [weak](const HttpResponse& response){
            const QString key = QJsonDocument::fromJson(response.body).object().value("key").toString();
            finish(
                weak, response.ok() ? key : QString(),
                !response.ok() ? error_of(response) :
                key.isEmpty() ? tr_ui("OpenRouter gave no key: the sign-in was not completed.") : QString()
            );
        });
        return tr_ui("Go back to AIPlaysAll: it finishes signing in. You can close this page.");
    }
};

OpenRouterLogin::OpenRouterLogin(
    HttpTransport& transport,
    std::function<void(const QString& key, const QString& error)> done
)
    : m_shared(std::make_shared<Shared>(transport))
{
    m_shared->done = std::move(done);
}

OpenRouterLogin::~OpenRouterLogin(){
    m_shared->done = nullptr;
    if (m_shared->call){
        m_shared->call->abort();
    }
}

QUrl OpenRouterLogin::start(){
    const std::weak_ptr<Shared> weak = m_shared;
    m_shared->verifier = BrowserLogin::random_text();
    //  (A path that only this program knows.)
    if (!m_shared->browser.wait("/openrouter/" + BrowserLogin::random_text(), SIGN_IN_MS, [weak](const QUrlQuery* brought){
        return Shared::came_back(weak, brought);
    })){
        return QUrl();
    }
    return QUrl::fromEncoded(
        QByteArray(SIGN_IN_PAGE) + "?callback_url=" +
        QUrl::toPercentEncoding(QString::fromLatin1(m_shared->browser.address())) +
        "&code_challenge=" + BrowserLogin::challenge_of(m_shared->verifier) + "&code_challenge_method=S256"
    );
}


}
}
}

/*  AIPlaysAll Assistant: OpenRouter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  OpenRouter (https://openrouter.ai) sells nearly every AI with one key: GPT,
 *  Gemini, Grok, Claude and many open models. It takes requests as Claude's
 *  own API does, at https://openrouter.ai/api/v1/messages, for all of them.
 *  So the client of Assistant_Claude.h asks these too; what is different at
 *  OpenRouter is here: its list of models with their prices, what its errors
 *  mean, the check of a key, and signing in with the browser.
 *
 *  Written after OpenRouter's own documentation and SDK of December 2026. It was
 *  not tried with a real key yet: the build machine has none.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_OpenRouter_H
#define PokemonAutomation_AIPlaysAll_Assistant_OpenRouter_H

#include <functional>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QUrl>
#include "Assistant_AiService.h"
#include "Assistant_Claude.h"
#include "Assistant_Http.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  OtherModel::base_url of a model there.
inline constexpr const char* OPENROUTER_URL = "https://openrouter.ai/api";

//  Its model is one of Anthropic's: it takes what Claude's own API takes.
bool is_claude_at_openrouter(const QString& model);

//  What to tell the user about an error of OpenRouter. (Also for the tests.)
QString openrouter_error_text(const QString& type, int status, const QString& message);

//  The messages with each picture out of the result of a tool, and behind the
//  results in the same message. Claude takes a picture as the result of a
//  tool; for the other makers, and for local models, it is not said anywhere
//  that it arrives, while a picture in a message of the user does with all of
//  them that see pictures.
QJsonArray pictures_after_results(const QJsonArray& messages);
//  A conversation for a model that sees none: a line instead of each.
QJsonArray without_pictures(const QJsonArray& messages);


//  Its models that can play here: they call tools, and OpenRouter takes a
//  request as Claude's API does for them. By name ("Google: ...",
//  "OpenAI: ..."). A model that cannot see pictures is among them, and says so
//  in its facts: it can still chat. (Also for the tests.)
std::vector<ModelChoice> read_openrouter_models(const QByteArray& body);
//  The same, from OpenRouter itself. Needs no key and costs nothing.
std::shared_ptr<HttpCall> list_openrouter_models(
    HttpTransport& transport,
    std::function<void(const std::vector<ModelChoice>& models, const QString& error)> done
);

//  "Per million tokens: $2.00 read, $10.00 written. Sees pictures."
QString model_facts_text(const ModelFacts& facts);


struct OpenRouterKey{
    //  For the user. Empty: OpenRouter takes the key.
    QString error;
    //  What the key may still cost, in US dollars. Negative: no limit is set.
    double left_usd = -1;
    //  No credit was ever bought: only the free models work.
    bool free_only = false;
};
//  Asks OpenRouter about a key. Costs nothing.
std::shared_ptr<HttpCall> check_openrouter_key(
    HttpTransport& transport, const QString& key,
    std::function<void(const OpenRouterKey& answer)> done
);


//  Signing in with the browser instead of copying a key (OAuth with PKCE): the
//  user signs in at openrouter.ai and says yes, the browser comes back to this
//  computer with a code, and the code gets a key that is only this program's.
//  The user can take it back at OpenRouter at any time.
class OpenRouterLogin{
public:
    //  "done" is called once, with the key or with the reason there is none.
    OpenRouterLogin(
        HttpTransport& transport,
        std::function<void(const QString& key, const QString& error)> done
    );
    ~OpenRouterLogin();
    OpenRouterLogin(const OpenRouterLogin&) = delete;
    void operator=(const OpenRouterLogin&) = delete;

    //  Waits for the browser from now on. The page to open in it, or empty
    //  when the program cannot wait here.
    QUrl start();

    //  What goes along with the page: the hash of the secret, as PKCE wants it.
    static QByteArray challenge_of(const QByteArray& verifier);
    //  The code in the first line of what the browser asks ("GET
    //  /<path>?code=... HTTP/1.1"). False: it is not about signing in. An empty
    //  code: the user said no.
    static bool read_answer(const QByteArray& request, const QByteArray& path, QString& code);

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared;
};



}
}
}
#endif

/*  AIPlaysAll Assistant: OpenAI
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  GPT, straight from its maker, with a key of the user's own. OpenAI has an API
 *  of another shape than Claude's: the Responses API
 *  (https://developers.openai.com/api/docs/guides/migrate-to-responses), the
 *  one with which its models call tools. The client of Assistant_Claude.h stays
 *  the only one that asks an AI: what it wants to send is turned into a request
 *  of OpenAI here, and what comes back into the events that Claude would have
 *  sent.
 *
 *  -   OpenAI keeps nothing of a conversation ("store" is off): each request
 *      sends all of it. What it sends more than once is billed at a fraction of
 *      the price, by itself.
 *  -   What the model thought has to go back with the results of its tools. It
 *      comes encrypted, and stays in the conversation as the signature of an
 *      empty thinking block, with the rest of the answer as OpenAI wrote it.
 *  -   A picture goes along as the result of a tool, as with Claude.
 *
 *  Written after OpenAI's own documentation and its Python SDK (3.76.1) of
 *  December 2026. It was not tried with a real key yet: the build machine has
 *  none.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_OpenAi_H
#define PokemonAutomation_AIPlaysAll_Assistant_OpenAi_H

#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "Assistant_AiService.h"
#include "Assistant_Claude.h"
#include "Assistant_Http.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  OtherModel::base_url of a model there, and where it is asked.
inline constexpr const char* OPENAI_URL = "https://api.openai.com";
inline constexpr const char* OPENAI_RESPONSES_PATH = "/v1/responses";


//  The models that are offered before OpenAI was asked for its list, the
//  cheapest first, with the prices of December 2026.
const std::vector<ModelChoice>& openai_models();
//  A model by its id: its name, what it costs and what it can do. Of one that is
//  not known here the price is a guess: of a newer one that of its line
//  ("...-sol"), of any other that of the most expensive one. A limit in dollars
//  then still ends what it has to end.
ModelChoice openai_model(const QString& id);
//  Whether a text can be the id of a model that answers (and not, say, a key
//  that was pasted in the wrong field).
bool is_openai_model_id(const QString& text);

//  What OpenAI has for a key.
struct OpenAiList{
    //  The models above that the key can use, and newer ones of their lines. Of a
    //  key that has none of them: the older ones that are known here.
    std::vector<ModelChoice> models;
    //  Everything in the list, by id (it has only names, of all that OpenAI
    //  sells). Empty: the key works, but may not see the list.
    QStringList ids;
    //  Not empty: what went wrong, for the user, and what kind of thing it is, as
    //  in OpenAiError.
    QString error;
    QString error_type;

    bool lacks(const QString& id) const{ return !ids.isEmpty() && !ids.contains(id); }
};
//  (Also for the tests.)
OpenAiList read_openai_models(const QByteArray& body);
//  From OpenAI itself: also the test of a key. Costs nothing.
std::shared_ptr<HttpCall> list_openai_models(
    HttpTransport& transport, const QString& key,
    std::function<void(const OpenAiList& list)> done
);

std::vector<HttpHeader> openai_headers(const QString& key);


//  What went wrong at OpenAI, in the words that Claude's API has for it: what
//  the client does about it is the same then.
struct OpenAiError{
    int status = 0;
    QString type;
    QString message;
    //  OpenAI's own word for it ("credit_balance_exhausted").
    QString code;
};
//  "status": 0 for an error in the middle of an answer.
OpenAiError openai_error(int status, const QJsonObject& error);
//  Of an answer that is not a stream: its body.
OpenAiError read_openai_error(int status, const QByteArray& body);
//  What to tell the user about it. (Also for the tests.)
QString openai_error_text(const QString& type, const QString& message, const QString& code);


//  A request as Claude's API takes it (the whole body), as the Responses API
//  wants it.
QJsonObject openai_request(const QJsonObject& body);


//  An answer of the Responses API as it streams in, passed on as the events of
//  Claude's API.
class OpenAiStream{
public:
    explicit OpenAiStream(MessageStream& out)
        : m_out(out)
    {}

    void feed(const QByteArray& piece);
    //  No more pieces come. (finish() of the other stream comes after it.)
    void finish();

    //  OpenAI said that this was all, or that it failed. Until then it did not say
    //  what the answer used.
    bool ended() const{ return m_ended; }
    //  Of an answer that failed halfway.
    const OpenAiError& error() const{ return m_error; }

private:
    struct Part{
        int index;
        //  Something of what is in it was passed on.
        bool told = false;
        bool closed = false;
    };
    //  A text by its place in the answer and in its message; a call of a tool by
    //  its place and -1.
    using Place = std::pair<int, int>;

    void handle_line(const QByteArray& line);
    void handle_event(const QJsonObject& event);
    void pass_on(const QJsonObject& event);
    void begin(const QJsonObject& response);
    Part& text_part(Place place);
    void add_text(Place place, const QString& text);
    Part& call_part(int place, const QJsonObject& call);
    void add_input(Part& part, const QString& json);
    void close(Part& part);
    void item_done(int place, const QJsonObject& item);
    void end(const QJsonObject& response, bool whole);
    void fail(const QJsonObject& error, const QJsonObject& response);

private:
    MessageStream& m_out;
    QByteArray m_buffer;
    QByteArray m_data;
    bool m_begun = false;
    bool m_ended = false;
    bool m_refused = false;
    bool m_told = false;
    //  (0 is for what goes back to OpenAI: see end().)
    int m_next = 1;
    std::map<Place, Part> m_parts;
    std::map<int, QJsonObject> m_items;
    OpenAiError m_error;
};



}
}
}
#endif

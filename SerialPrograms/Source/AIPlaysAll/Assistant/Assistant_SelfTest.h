/*  AIPlaysAll Assistant: Self Test
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For the test of the interface that every build runs
 *  (AIPlaysAll_SelfTest.cpp): the build machine has no API key and must
 *  not use one, so the test answers for Claude and for GitHub itself.
 *
 *  -   A made-up Claude and GitHub behind the same connection the real ones
 *      are reached through, and a made-up OpenRouter. Everything in front of it is the real thing:
 *      the conversation, the tools, the commit to a branch, the panel.
 *  -   Checks of the parts that need no connection at all: reading the
 *      API's stream, the prices, line ends, the keys' file.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_SelfTest_H
#define PokemonAutomation_AIPlaysAll_Assistant_SelfTest_H

#include <functional>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include "Assistant_Http.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


//  A made-up Claude and GitHub.
class TestBackend{
public:
    TestBackend();
    ~TestBackend();
    TestBackend(const TestBackend&) = delete;
    void operator=(const TestBackend&) = delete;

    //  A connection that this backend answers. The backend has to stay
    //  for as long as the connection is used.
    std::unique_ptr<HttpTransport> make_transport();

    //  What Claude answers to the requests that come, in this order: a
    //  tool call (with some text in front of it, if given), or an answer.
    void claude_calls(const QString& tool, const QJsonObject& input, const QString& text_before = QString());
    void claude_says(const QString& text);
    //  ... or several tool calls in one answer.
    void claude_calls_at_once(const std::vector<std::pair<QString, QJsonObject>>& calls);

    //  The repository's base branch and a source file on it.
    static const char* const BASE_BRANCH;
    static const char* const SOURCE_FILE;
    //  The state of the made-up GitHub.
    bool has_branch(const QString& branch) const;
    QByteArray file_on(const QString& branch, const QString& path) const;
    int requests_to_claude() const;
    //  The body of the last one.
    QByteArray last_request() const;

    //  The made-up OpenRouter: its key, which signing in gives (the code is
    //  "a+code", and "page" is the one that the program opens for it), and what
    //  its models were asked. They answer what claude_calls() and claude_says()
    //  set.
    static const char* const OPENROUTER_KEY;
    void signs_in_with(const QUrl& page);
    std::vector<QByteArray> requests_to_openrouter() const;
    //  The made-up OpenAI: the same, with a key to paste. Or signed in with
    //  ChatGPT: signs_in_with() its page, and "a+code" and CHATGPT_CLIENT come
    //  back with the browser.
    static const char* const OPENAI_KEY;
    static const char* const CHATGPT_CLIENT;
    static const char* const CHATGPT_NAME;
    std::vector<QByteArray> requests_to_openai() const;
    std::vector<QByteArray> requests_to_chatgpt() const;
    //  The tokens given until now do not work any more, but the next one does.
    void ends_chatgpt_token();

    //  What it holds: shared with its connections.
    struct Data;

private:
    std::shared_ptr<Data> m_data;
};


//  The checks that need no connection. "report" gets a line for each
//  check that failed. Returns how many checks were made and how many
//  failed. "folder": a folder to write a file with made-up keys in.
struct CheckResult{
    int checks = 0;
    int failed = 0;
};
CheckResult run_checks(const QString& folder, const std::function<void(const QString& line)>& report);



}
}
}
#endif

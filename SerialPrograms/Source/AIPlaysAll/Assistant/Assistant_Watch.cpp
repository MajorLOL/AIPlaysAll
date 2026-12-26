/*  AIPlaysAll Assistant: Claude watches a long run
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_Service.h"
#include "Assistant_Models.h"
#include "Assistant_Watch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

const char* const WATCH_MODEL = Models::WATCH;

const char* const WATCH_INSTRUCTIONS =
    "You check the video of a game console while a program plays a game on it by itself. You get one "
    "picture of what the console shows right now. Say whether it is the game, as a program that plays the "
    "game expects it, or something that program cannot handle.\n\n"
    "Answer with one JSON object and nothing else: {\"state\": \"...\", \"what\": \"...\"}. \"what\" is one "
    "short sentence on what you see. \"state\" is one of:\n"
    "- \"game\": a game is on the screen. Menus, battles, dialogs, the map, a dark cave, a loading screen and "
    "a fade between two screens are all the game.\n"
    "- \"no_signal\": no picture of a console: black with a \"no signal\" message, colour bars, a picture "
    "that is broken up or frozen in a smear, the capture software's own screen.\n"
    "- \"home\": the console's own menus (the HOME menu, the system settings, the list of games), not a "
    "game.\n"
    "- \"error\": an error message of the console or the game, \"the software was closed\", a controller "
    "that was disconnected, an update that is asked for.\n"
    "- \"other\": something else that a program playing the game would not expect.\n"
    "When you are not sure, say \"game\".";

}


ClaudeRequest watch_request(const QByteArray& picture, const QString& program){
    const bool jpeg = picture.size() >= 3 &&
        (unsigned char)picture[0] == 0xff &&
        (unsigned char)picture[1] == 0xd8 &&
        (unsigned char)picture[2] == 0xff;
    ClaudeRequest request;
    request.use = AiUse::PLAY;
    request.model = WATCH_MODEL;
    request.max_tokens = 300;
    request.effort = "low";
    request.system = WATCH_INSTRUCTIONS;
    request.messages = QJsonArray{
        QJsonObject{
            {"role", "user"},
            {"content", QJsonArray{
                QJsonObject{
                    {"type", "image"},
                    {"source", QJsonObject{
                        {"type", "base64"},
                        {"media_type", jpeg ? "image/jpeg" : "image/png"},
                        {"data", QString::fromLatin1(picture.toBase64())},
                    }},
                },
                QJsonObject{
                    {"type", "text"},
                    {"text", "The program that runs: \"" + program.left(120) + "\". Is this the game?"},
                },
            }},
        },
    };
    return request;
}

WatchVerdict parse_watch_answer(const QString& text){
    WatchVerdict verdict;
    const qsizetype start = text.indexOf('{');
    const qsizetype end = text.lastIndexOf('}');
    if (start < 0 || end <= start){
        return verdict;
    }
    const QJsonObject object = QJsonDocument::fromJson(text.mid(start, end - start + 1).toUtf8()).object();
    const QString state = object.value("state").toString().trimmed().toLower();
    verdict.what = object.value("what").toString().trimmed().left(300);
    if (state == "game"){
        verdict.state = WatchState::GAME;
    }else if (state == "no_signal"){
        verdict.state = WatchState::NO_SIGNAL;
    }else if (state == "home"){
        verdict.state = WatchState::HOME;
    }else if (state == "error"){
        verdict.state = WatchState::ERROR_MESSAGE;
    }else if (state == "other"){
        verdict.state = WatchState::OTHER;
    }
    return verdict;
}

QString watch_state_text(WatchState state){
    switch (state){
    case WatchState::GAME:
        return tr_ui("the game");
    case WatchState::NO_SIGNAL:
        return tr_ui("no picture from the console");
    case WatchState::HOME:
        return tr_ui("the console's own menu, not the game");
    case WatchState::ERROR_MESSAGE:
        return tr_ui("an error message");
    case WatchState::OTHER:
        return tr_ui("something the program does not expect");
    case WatchState::UNKNOWN:
        break;
    }
    return tr_ui("an answer that could not be read");
}


Watcher::Watcher(ClaudeClient& claude, const AppHooks& hooks, Report report)
    : m_claude(claude)
    , m_hooks(hooks)
    , m_report(std::move(report))
    , m_timer(std::make_unique<QTimer>())
    , m_alive(std::make_shared<bool>(true))
{
    QObject::connect(m_timer.get(), &QTimer::timeout, m_timer.get(), [this]{
        check_now();
    });
}

Watcher::~Watcher(){
    *m_alive = false;
    if (m_call){
        m_call->abort();
    }
}

void Watcher::set_minutes(int minutes){
    m_minutes = std::clamp(minutes, 0, 24 * 60);
    if (m_minutes == 0){
        m_timer->stop();
        return;
    }
    m_timer->start(m_minutes * 60 * 1000);
}

void Watcher::check_now(){
    look(false);
}

void Watcher::no_verdict(const QString& why){
    if (why != m_problem && !why.isEmpty()){
        global_logger_tagged().log("The AI's watch: no verdict on the picture. " + why.toStdString(), COLOR_ORANGE);
    }
    m_problem = why;
}

void Watcher::look(bool second){
    if (m_call || !m_hooks.open_program || !m_hooks.look_at_game){
        return;
    }
    const OpenProgramInfo program = m_hooks.open_program();
    if (!program.open || !program.running){
        //  Nothing runs: what was reported is over.
        m_reported = false;
        return;
    }
    const OtherModel other = m_claude.other_model(AiUse::PLAY);
    if (!other.pictures){
        no_verdict(no_pictures_text(other));
        return;
    }
    const GameLook picture = m_hooks.look_at_game("full", 1);
    if (picture.image.isEmpty()){
        //  A program without a console's video (the phone, the settings).
        return;
    }
    const QString name = program.name;
    std::shared_ptr<bool> alive = m_alive;
    m_call = m_claude.send(
        watch_request(picture.image, name),
        ClaudeEvents(),
        [this, alive, second, name](const ClaudeReply& reply){
            if (!*alive){
                return;
            }
            m_call.reset();
            if (!reply.ok){
                //  No key, the limit of the day, the network: no verdict.
                no_verdict(reply.error_message);
                return;
            }
            QString text;
            for (const QJsonValue& block : reply.content){
                if (block.toObject().value("type").toString() == "text"){
                    text += block.toObject().value("text").toString();
                }
            }
            const WatchVerdict verdict = parse_watch_answer(text);
            no_verdict(verdict.state == WatchState::UNKNOWN ? watch_state_text(WatchState::UNKNOWN) : QString());
            judged(verdict, second, name);
        }
    );
}

void Watcher::judged(const WatchVerdict& verdict, bool second, const QString& program){
    if (verdict.state == WatchState::GAME || verdict.state == WatchState::UNKNOWN){
        if (m_reported && verdict.state == WatchState::GAME){
            m_reported = false;
            if (m_report){
                m_report(tr_ui("The AI's watch: the picture of \"%1\" shows the game again.").arg(program), false);
            }
        }
        return;
    }
    if (!second){
        //  Once more in a while, before anyone is told.
        std::shared_ptr<bool> alive = m_alive;
        QTimer::singleShot(m_recheck_ms, m_timer.get(), [this, alive]{
            if (*alive){
                look(true);
            }
        });
        return;
    }
    if (m_reported){
        return;
    }
    m_reported = true;
    if (m_report){
        QString line = tr_ui(
            "The AI's watch: the picture of \"%1\" shows %2, twice in a row. The program goes on; look at the "
            "console."
        ).arg(program, watch_state_text(verdict.state));
        if (!verdict.what.isEmpty()){
            line += " " + tr_ui("AI: \"%1\"").arg(verdict.what);
        }
        m_report(line, true);
    }
}



}
}
}

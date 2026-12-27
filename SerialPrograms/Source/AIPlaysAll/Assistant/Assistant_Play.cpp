/*  AIPlaysAll Assistant: Play
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <algorithm>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <utility>
#include <QBuffer>
#include <QByteArray>
#include <QCoreApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "Assistant_Agent.h"
#include "Assistant_Models.h"
#include "Assistant_Service.h"
#include "Assistant_Play.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

//  Runs "work" in the thread of the interface, some time soon. False if
//  there is no interface (any more).
bool post(std::function<void()> work){
    QCoreApplication* application = QCoreApplication::instance();
    if (application == nullptr){
        return false;
    }
    return QMetaObject::invokeMethod(application, std::move(work), Qt::QueuedConnection);
}

//  How long a waiting program sleeps between two looks.
const std::chrono::milliseconds LOOK_EVERY(20);

}



std::string play_picture(
    const ImageViewRGB32& screen, int width, int height, int enlarge,
    PlayPictureFormat format
){
    if (!screen || width <= 0 || height <= 0 || enlarge <= 0){
        return std::string();
    }
    const QImage frame = to_QImage_ref(screen);
    QImage picture = frame.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (enlarge > 1){
        picture = picture.scaled(width * enlarge, height * enlarge, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }
    //  Without transparency: there is none, and the file is smaller.
    picture = picture.convertToFormat(QImage::Format_RGB888);
    auto packed = [&](const char* kind, int quality){
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::WriteOnly) || !picture.save(&buffer, kind, quality)){
            return std::string();
        }
        return std::string(bytes.constData(), (size_t)bytes.size());
    };
    if (format == PlayPictureFormat::JPEG){
        //  (Qt reads and writes JPEG through a plugin: without it, a PNG.)
        std::string jpeg = packed("JPG", 82);
        if (!jpeg.empty()){
            return jpeg;
        }
    }
    return packed("PNG", -1);
}



namespace{

const LookArea LOOK_AREAS[] = {
    {"full",            0.00, 0.00, 1.00, 1.00},
    {"top",             0.00, 0.00, 1.00, 0.50},
    {"bottom",          0.00, 0.50, 1.00, 0.50},
    {"left",            0.00, 0.00, 0.50, 1.00},
    {"right",           0.50, 0.00, 0.50, 1.00},
    {"center",          0.25, 0.25, 0.50, 0.50},
    {"top-left",        0.00, 0.00, 0.50, 0.50},
    {"top-right",       0.50, 0.00, 0.50, 0.50},
    {"bottom-left",     0.00, 0.50, 0.50, 0.50},
    {"bottom-right",    0.50, 0.50, 0.50, 0.50},
};

}

const LookArea* find_look_area(const std::string& name){
    std::string lower;
    for (char c : name){
        lower += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
    }
    for (const LookArea& area : LOOK_AREAS){
        if (lower == area.name){
            return &area;
        }
    }
    return nullptr;
}

std::string look_area_names(){
    std::string names;
    for (const LookArea& area : LOOK_AREAS){
        names += (names.empty() ? "" : ", ") + std::string(area.name);
    }
    return names;
}

std::string look_picture(const ImageViewRGB32& frame, const LookArea& area, int width, int* picture_width, int* picture_height){
    if (picture_width != nullptr){
        *picture_width = 0;
    }
    if (picture_height != nullptr){
        *picture_height = 0;
    }
    if (!frame || frame.width() == 0 || frame.height() == 0){
        return std::string();
    }
    const size_t x = std::min((size_t)((double)frame.width() * area.x), frame.width() - 1);
    const size_t y = std::min((size_t)((double)frame.height() * area.y), frame.height() - 1);
    const size_t part_width = std::max<size_t>(1, std::min(frame.width() - x, (size_t)((double)frame.width() * area.width + 0.5)));
    const size_t part_height = std::max<size_t>(1, std::min(frame.height() - y, (size_t)((double)frame.height() * area.height + 0.5)));
    const ImageViewRGB32 part = frame.sub_image(x, y, part_width, part_height);
    const bool whole = area.width >= 1.0 && area.height >= 1.0;
    double out_width = (double)width * area.width * (whole ? 1.0 : 2.0);
    out_width = std::min(out_width, (double)part_width);
    out_width = std::max(out_width, 16.0);
    const double out_height = std::max(16.0, out_width * (double)part_height / (double)part_width);
    const int w = (int)(out_width + 0.5);
    const int h = (int)(out_height + 0.5);
    std::string picture = play_picture(part, w, h, 1, PlayPictureFormat::JPEG);
    if (!picture.empty()){
        if (picture_width != nullptr){
            *picture_width = w;
        }
        if (picture_height != nullptr){
            *picture_height = h;
        }
    }
    return picture;
}



struct PlaySession::Shared : public std::enable_shared_from_this<PlaySession::Shared>{
    //  For both threads, under the lock. An event belongs to the
    //  conversation it was made in: the program only takes those of the
    //  one it asked for last.
    struct Queued{
        uint64_t conversation = 0;
        PlayEvent event;
    };
    mutable Mutex lock;
    std::deque<Queued> queue;
    uint64_t wanted_conversation = 0;
    PlayUsage usage;

    //  The rest only in the thread of the interface.
    Setup setup;
    //  The service whose connection the agent uses.
    Service* service = nullptr;
    ToolSet tools;
    std::unique_ptr<Agent> agent;
    uint64_t conversation = 0;
    //  What Claude wrote and no event took along yet.
    QString said;
    //  Of the conversation that goes on: what is in "usage" already.
    Usage counted;
    //  The calls that wait for what came of them.
    uint64_t calls = 0;
    std::map<std::string, std::function<void(ToolResult result)>> waiting;

    void push(PlayEvent event);
    void fail(const std::string& why);

    void refresh_ask();
    bool open();
    void close(const std::string& why);
    void start(const std::string& message, uint64_t number);
    void say(const std::string& message);
    void retry();
    void finish(const std::string& id, const PlayResult& result);
    void on_usage(const Usage& total);
    void on_finished(const TurnEnd& end);
};

void PlaySession::Shared::push(PlayEvent event){
    Queued queued;
    queued.conversation = conversation;
    queued.event = std::move(event);
    LockGuard<Mutex> lg(lock);
    queue.emplace_back(std::move(queued));
}

void PlaySession::Shared::fail(const std::string& why){
    PlayEvent event;
    event.kind = PlayEvent::Kind::FAILED;
    event.message = why;
    push(std::move(event));
}

//  The other AI is looked up once, for its price to stay the same. But its key
//  and its address are always the ones in the settings: a key that the user
//  took out is not used any more.
void PlaySession::Shared::refresh_ask(){
    if (!setup.ai || !agent || service == nullptr || service != Service::instance()){
        return;
    }
    Agent::Settings& settings = agent->settings();
    if (!settings.ask){
        return;
    }
    const OtherModel now = service->model_of(setup.ai->service, settings.model, settings.use);
    if (now.key == settings.ask->key && now.base_url == settings.ask->base_url){
        return;
    }
    OtherModel changed = *settings.ask;
    changed.key = now.key;
    changed.base_url = now.base_url;
    settings.ask = std::make_shared<const OtherModel>(std::move(changed));
}

//  An agent on the connection of the service there is right now.
bool PlaySession::Shared::open(){
    Service* current = Service::instance();
    if (agent && service == current){
        return true;
    }
    close(std::string());
    if (current == nullptr){
        return false;
    }
    service = current;

    const std::weak_ptr<Shared> weak = weak_from_this();
    if (tools.size() == 0){
        for (const PlayTool& definition : setup.tools){
            Tool tool;
            tool.name = QString::fromStdString(definition.name);
            tool.description = QString::fromStdString(definition.description);
            tool.input_schema = QJsonDocument::fromJson(QByteArray::fromStdString(definition.input_schema)).object();
            const std::string name = definition.name;
            //  Handed to the program, which runs it on the console. Its
            //  result comes with finish().
            tool.run = [weak, name](
                const QJsonObject& input, const ToolCallContext& context,
                std::function<void(ToolResult result)> done
            ){
                const std::shared_ptr<Shared> self = weak.lock();
                if (!self){
                    done(ToolResult::error("The program has stopped."));
                    return;
                }
                PlayEvent event;
                event.kind = PlayEvent::Kind::CALL;
                event.calls_left = context.calls_left;
                event.call.id = std::to_string(++self->calls);
                event.call.name = name;
                event.call.input = QJsonDocument(input).toJson(QJsonDocument::Compact).toStdString();
                event.said = self->said.toStdString();
                self->said.clear();
                self->waiting[event.call.id] = std::move(done);
                self->push(std::move(event));
            };
            tools.add(std::move(tool));
        }
    }

    agent = std::make_unique<Agent>(current->claude(), tools);
    agent->settings().use = setup.viewers ? AiUse::VIEWERS : AiUse::PLAY;
    Agent::Events events;
    events.text = [weak](const QString& text){
        if (const std::shared_ptr<Shared> self = weak.lock()){
            self->said += text;
        }
    };
    events.text_restart = [weak]{
        if (const std::shared_ptr<Shared> self = weak.lock()){
            self->said.clear();
        }
    };
    events.usage = [weak](const Usage& total){
        if (const std::shared_ptr<Shared> self = weak.lock()){
            self->on_usage(total);
        }
    };
    events.finished = [weak](const TurnEnd& end){
        if (const std::shared_ptr<Shared> self = weak.lock()){
            self->on_finished(end);
        }
    };
    agent->set_events(std::move(events));

    current->at_end(this, [weak]{
        if (const std::shared_ptr<Shared> self = weak.lock()){
            self->close("The AI's connection was closed.");
        }
    });
    return true;
}

//  Without the agent from here on. With "why": the program is told.
void PlaySession::Shared::close(const std::string& why){
    if (service != nullptr){
        service->forget_end(this);
        service = nullptr;
    }
    //  The calls that wait get no answer any more: their conversation ends
    //  with the agent.
    waiting.clear();
    agent.reset();
    counted = Usage();
    said.clear();
    if (!why.empty()){
        fail(why);
    }
}

void PlaySession::Shared::start(const std::string& message, uint64_t number){
    conversation = number;
    if (!open()){
        fail("The AI is not available: the program's window is closing.");
        return;
    }
    waiting.clear();
    agent->clear();
    counted = Usage();
    said.clear();
    {
        LockGuard<Mutex> lg(lock);
        usage.conversation_tokens = 0;
    }
    Agent::Settings& settings = agent->settings();
    settings.model = QString::fromStdString(setup.model);
    if (setup.ai){
        //  (Claude itself: the model that is not active.)
        settings.model = QString::fromStdString(setup.ai->model);
        settings.ask = std::make_shared<const OtherModel>(
            service->model_of(setup.ai->service, settings.model, settings.use)
        );
    }
    settings.system = QString::fromStdString(setup.system);
    settings.effort = QString::fromStdString(setup.effort);
    settings.max_tokens = setup.max_tokens;
    //  The program has its own limits: on actions and on cost.
    settings.max_rounds = std::numeric_limits<int>::max();
    settings.spend_limit_usd = 0;
    agent->ask(QString::fromStdString(message));
    if (!agent->busy()){
        fail("The conversation could not be started: its first message was empty.");
    }
}

void PlaySession::Shared::say(const std::string& message){
    if (!agent || service != Service::instance()){
        close("The AI's connection was closed.");
        return;
    }
    if (agent->busy()){
        return;
    }
    refresh_ask();
    agent->ask(QString::fromStdString(message));
}

void PlaySession::Shared::retry(){
    if (!agent || service != Service::instance()){
        close("The AI's connection was closed.");
        return;
    }
    if (agent->busy()){
        return;
    }
    refresh_ask();
    agent->go_on();
    if (!agent->busy()){
        fail("There is nothing to try again.");
    }
}

void PlaySession::Shared::finish(const std::string& id, const PlayResult& result){
    const auto found = waiting.find(id);
    if (found == waiting.end()){
        //  Of a conversation that was dropped in the meantime.
        return;
    }
    const std::function<void(ToolResult result)> done = std::move(found->second);
    waiting.erase(found);
    ToolResult tool_result;
    tool_result.text = QString::fromStdString(result.text);
    tool_result.is_error = result.is_error;
    tool_result.image = QByteArray(result.image.data(), (qsizetype)result.image.size());
    refresh_ask();
    done(std::move(tool_result));
}

void PlaySession::Shared::on_usage(const Usage& total){
    LockGuard<Mutex> lg(lock);
    usage.requests += (uint64_t)(total.requests - counted.requests);
    usage.tokens += (uint64_t)(total.tokens() - counted.tokens());
    usage.sent_bytes += (uint64_t)(total.sent - counted.sent);
    usage.cost_usd += total.cost_usd - counted.cost_usd;
    usage.cost_known = usage.cost_known && total.cost_known;
    usage.conversation_tokens = agent ? (uint64_t)agent->conversation_tokens() : 0;
    counted = total;
}

void PlaySession::Shared::on_finished(const TurnEnd& end){
    PlayEvent event;
    switch (end.kind){
    case TurnEnd::Kind::STOPPED:
        //  Only this session stops a turn, and then it does not wait for it.
        return;
    case TurnEnd::Kind::ANSWERED:
        event.kind = PlayEvent::Kind::ANSWERED;
        break;
    case TurnEnd::Kind::CUT_OFF:
        event.kind = PlayEvent::Kind::CUT_OFF;
        break;
    case TurnEnd::Kind::REFUSED:
        event.kind = PlayEvent::Kind::REFUSED;
        break;
    case TurnEnd::Kind::FAILED:
    case TurnEnd::Kind::ROUND_LIMIT:
    case TurnEnd::Kind::SPEND_LIMIT:
        event.kind = PlayEvent::Kind::FAILED;
        break;
    }
    event.message = end.message.toStdString();
    event.said = said.toStdString();
    said.clear();
    push(std::move(event));
}



namespace{

//  Asks "question" in the thread of the interface, and waits until it calls
//  back with the answer, now or later. False: there is no interface.
template <typename Type>
bool ask_interface_later(
    CancellableScope& scope, std::function<void(std::function<void(Type answer)> done)> question, Type& text
){
    struct Answer{
        Mutex lock;
        bool there = false;
        Type text;
    };
    const std::shared_ptr<Answer> answer = std::make_shared<Answer>();
    const bool posted = post([answer, question = std::move(question)]{
        question([answer](Type said){
            LockGuard<Mutex> lg(answer->lock);
            answer->text = std::move(said);
            answer->there = true;
        });
    });
    if (!posted){
        return false;
    }
    while (true){
        {
            LockGuard<Mutex> lg(answer->lock);
            if (answer->there){
                text = answer->text;
                return true;
            }
        }
        scope.wait_for(LOOK_EVERY);
    }
}

//  What "question" says in the thread of the interface. False: there is no
//  interface.
bool ask_interface(CancellableScope& scope, std::function<std::string()> question, std::string& text){
    return ask_interface_later<std::string>(scope, [question = std::move(question)](std::function<void(std::string)> done){
        done(question());
    }, text);
}


//  What the service knows of that AI now.
PlayAiFacts facts_of(Service& service, const PlayAi& ai){
    PlayAiFacts facts;
    facts.ai = ai;
    if (ai.service == AiService::CLAUDE){
        const QString id = QString::fromStdString(ai.model).trimmed();
        facts.ai.model = id.toStdString();
        facts.name = facts.ai.model;
        for (const std::vector<ModelChoice>* models : {&known_models(), &service.models()}){
            for (const ModelChoice& model : *models){
                if (model.id == id){
                    facts.name = model.name.toStdString();
                }
            }
        }
        if (!id.startsWith("claude-")){
            facts.why_not = tr_ui("Claude has no model \"%1\".").arg(id).toStdString();
        }else if (!service.secrets().has(Secret::CLAUDE_API_KEY)){
            facts.why_not = tr_ui(
                "There is no Claude API key yet. Add one under Settings, AI services, in the AI Assistant."
            ).toStdString();
        }
        double usd = 0;
        const bool known = estimate_cost(id, 1, 0, 0, 1, usd);
        facts.price = known ? PlayAiFacts::Price::KNOWN : PlayAiFacts::Price::UNKNOWN;
        return facts;
    }

    const OtherModel model = service.model_of(ai.service, QString::fromStdString(ai.model), AiUse::PLAY);
    facts.ai.model = model.model.toStdString();
    facts.name = model.shown_name().toStdString();
    if (!model.ready()){
        facts.why_not = not_ready_text(model).toStdString();
    }else if (service.lacks_model(ai.service, model.model)){
        facts.why_not = tr_ui("The service has no model \"%1\".").arg(model.model).toStdString();
    }else if (!model.pictures){
        facts.why_not = no_pictures_text(model).toStdString();
    }
    if (model.on_plan){
        facts.price = PlayAiFacts::Price::PLAN;
        return facts;
    }
    if (!model.counted_like.isEmpty()){
        //  (The price of another model of this service.)
        facts.estimated = true;
        return facts;
    }
    switch (model.price()){
    case OtherModel::Price::FREE:
        facts.price = PlayAiFacts::Price::FREE;
        break;
    case OtherModel::Price::KNOWN:
        facts.price = PlayAiFacts::Price::KNOWN;
        break;
    case OtherModel::Price::UNKNOWN:
        break;
    }
    return facts;
}

}

std::string PlaySession::why_unavailable(CancellableScope& scope, bool pictures, bool viewers){
    std::string text;
    const bool asked = ask_interface(scope, [pictures, viewers]() -> std::string{
        const Service* service = Service::instance();
        if (service == nullptr){
            return "The AI is not available in this window.";
        }
        const OtherModel other = service->other_model(AiUse::PLAY);
        if (viewers && !serves(other.service, AiUse::VIEWERS)){
            return not_for_viewers_text().toStdString();
        }
        if (!service->has_ai(AiUse::PLAY)){
            return other.active()
                ? not_ready_text(other).toStdString()
                : "No AI is connected yet. Click \"AI Assistant\" along the top of the window and connect one there first.";
        }
        return pictures && !other.pictures ? no_pictures_text(other).toStdString() : std::string();
    }, text);
    return asked ? text : "The AI is not available: the program has no interface.";
}

std::string PlaySession::who_answers(CancellableScope& scope, const std::string& model){
    std::string text;
    ask_interface(scope, []() -> std::string{
        const Service* service = Service::instance();
        const OtherModel other = service == nullptr ? OtherModel() : service->other_model(AiUse::PLAY);
        return other.active() ? other.shown_name().toStdString() : std::string();
    }, text);
    return text.empty() ? model : text;
}

PlayAiFacts PlaySession::look_up(CancellableScope& scope, const PlayAi& ai){
    PlayAiFacts facts;
    const bool asked = ask_interface_later<PlayAiFacts>(scope, [ai](std::function<void(PlayAiFacts facts)> done){
        Service* service = Service::instance();
        if (service == nullptr){
            PlayAiFacts none;
            none.ai = ai;
            none.name = ai.model;
            none.why_not = "The AI is not available in this window.";
            done(std::move(none));
            return;
        }
        const bool has_list =
            ai.service == AiService::OPENAI || ai.service == AiService::CHATGPT || ai.service == AiService::OPENROUTER;
        const OtherModel model = service->model_of(ai.service, QString::fromStdString(ai.model), AiUse::PLAY);
        if (!has_list || model.key.isEmpty() || service->has_service_models(ai.service)){
            done(facts_of(*service, ai));
            return;
        }
        //  Its price, and whether the model is there at all. (Without an answer:
        //  as far as it is known here. The first request tells the rest.)
        service->refresh_service_models(ai.service, [ai, done](const QString&){
            if (Service* now = Service::instance()){
                done(facts_of(*now, ai));
            }
        });
    }, facts);
    if (!asked){
        facts.ai = ai;
        facts.name = ai.model;
        facts.why_not = "The AI is not available: the program has no interface.";
    }
    return facts;
}

PlaySession::PlaySession(Setup setup)
    : m_shared(std::make_shared<Shared>())
{
    m_shared->setup = std::move(setup);
}

PlaySession::~PlaySession(){
    //  The agent goes where it lives: in the thread of the interface.
    const std::shared_ptr<Shared> shared = m_shared;
    post([shared]{
        shared->close(std::string());
    });
}

void PlaySession::start(const std::string& message){
    uint64_t number;
    {
        LockGuard<Mutex> lg(m_shared->lock);
        number = ++m_shared->wanted_conversation;
        m_shared->queue.clear();
    }
    const std::shared_ptr<Shared> shared = m_shared;
    const bool posted = post([shared, message, number]{
        shared->start(message, number);
    });
    if (!posted){
        Shared::Queued queued;
        queued.conversation = number;
        queued.event.kind = PlayEvent::Kind::FAILED;
        queued.event.message = "The AI is not available: the program has no interface.";
        LockGuard<Mutex> lg(m_shared->lock);
        m_shared->queue.emplace_back(std::move(queued));
    }
}

void PlaySession::say(const std::string& message){
    const std::shared_ptr<Shared> shared = m_shared;
    post([shared, message]{
        shared->say(message);
    });
}

void PlaySession::retry(){
    const std::shared_ptr<Shared> shared = m_shared;
    post([shared]{
        shared->retry();
    });
}

PlayEvent PlaySession::wait(CancellableScope& scope){
    while (true){
        {
            LockGuard<Mutex> lg(m_shared->lock);
            while (!m_shared->queue.empty()){
                Shared::Queued next = std::move(m_shared->queue.front());
                m_shared->queue.pop_front();
                //  Not what is left of an older conversation.
                if (next.conversation == m_shared->wanted_conversation){
                    return next.event;
                }
            }
        }
        scope.wait_for(LOOK_EVERY);
    }
}

void PlaySession::finish(const PlayCall& call, PlayResult result){
    const std::shared_ptr<Shared> shared = m_shared;
    const std::string id = call.id;
    post([shared, id, result]{
        shared->finish(id, result);
    });
}

void PlaySession::stop(CancellableScope& scope){
    const std::shared_ptr<Shared> shared = m_shared;
    std::string text;
    ask_interface(scope, [shared]() -> std::string{
        if (shared->agent){
            shared->agent->stop();
        }
        return std::string();
    }, text);
}

PlayUsage PlaySession::usage() const{
    LockGuard<Mutex> lg(m_shared->lock);
    return m_shared->usage;
}



}
}
}

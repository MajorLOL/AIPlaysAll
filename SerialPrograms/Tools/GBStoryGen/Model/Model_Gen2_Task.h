/*  Game Boy Story Generator: a game that runs frame by frame, written straight on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The parts of the model are coroutines: a text box says "co_await one_frame()"
 *  and goes on with the next frame of the game. A part that waits for another
 *  one ("co_await say(...)") lies below it on a stack; each frame the uppermost
 *  one goes on.
 *
 */

#ifndef GBStoryGen_Model_Gen2_Task_H
#define GBStoryGen_Model_Gen2_Task_H

#include <coroutine>
#include <exception>
#include <utility>
#include <vector>

namespace GBStoryGen{
namespace Gen2{


struct TaskStack{
    std::vector<std::coroutine_handle<>> parts;
    //  The part that ran gave up its frame.
    bool waits = false;
    //  More frames to pass before it goes on.
    int skips = 0;

    static TaskStack*& current(){
        static thread_local TaskStack* stack = nullptr;
        return stack;
    }
};

struct TaskEnd{
    bool await_ready() noexcept{ return false; }
    void await_suspend(std::coroutine_handle<>) noexcept{ TaskStack::current()->parts.pop_back(); }
    void await_resume() noexcept{}
};
struct TaskPromiseBase{
    std::exception_ptr error;

    std::suspend_always initial_suspend() noexcept{ return {}; }
    TaskEnd final_suspend() noexcept{ return {}; }
    void unhandled_exception(){ error = std::current_exception(); }
};

template <typename Type>
class [[nodiscard]] Task{
public:
    struct promise_type : TaskPromiseBase{
        Type value = Type();
        Task get_return_object(){ return Task(std::coroutine_handle<promise_type>::from_promise(*this)); }
        void return_value(Type given){ value = std::move(given); }
    };

    explicit Task(std::coroutine_handle<promise_type> handle) : m_handle(handle){}
    Task(Task&& other) noexcept : m_handle(std::exchange(other.m_handle, nullptr)){}
    Task(const Task&) = delete;
    void operator=(const Task&) = delete;
    ~Task(){
        if (m_handle){
            m_handle.destroy();
        }
    }

    bool await_ready() const{ return false; }
    void await_suspend(std::coroutine_handle<>){ TaskStack::current()->parts.push_back(m_handle); }
    Type await_resume(){
        if (m_handle.promise().error){
            std::rethrow_exception(m_handle.promise().error);
        }
        return std::move(m_handle.promise().value);
    }

private:
    std::coroutine_handle<promise_type> m_handle;
};

template <>
class [[nodiscard]] Task<void>{
public:
    struct promise_type : TaskPromiseBase{
        Task get_return_object(){ return Task(std::coroutine_handle<promise_type>::from_promise(*this)); }
        void return_void(){}
    };

    explicit Task(std::coroutine_handle<promise_type> handle) : m_handle(handle){}
    Task(Task&& other) noexcept : m_handle(std::exchange(other.m_handle, nullptr)){}
    Task(const Task&) = delete;
    void operator=(const Task&) = delete;
    ~Task(){
        if (m_handle){
            m_handle.destroy();
        }
    }

    bool await_ready() const{ return false; }
    void await_suspend(std::coroutine_handle<>){ TaskStack::current()->parts.push_back(m_handle); }
    void await_resume(){
        if (m_handle.promise().error){
            std::rethrow_exception(m_handle.promise().error);
        }
    }

    //  The lowest one has no other to wait for it.
    std::coroutine_handle<> handle() const{ return m_handle; }
    std::exception_ptr error() const{ return m_handle.promise().error; }

private:
    std::coroutine_handle<promise_type> m_handle;
};

//  "co_await Frames{2}": two frames of the game pass.
struct Frames{
    int count = 1;
    bool await_ready() const{ return count <= 0; }
    void await_suspend(std::coroutine_handle<>) const{
        TaskStack* const stack = TaskStack::current();
        stack->waits = true;
        stack->skips = count - 1;
    }
    void await_resume() const{}
};
inline Frames one_frame(){ return Frames{1}; }


}
}
#endif

/*  Redispatch
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <memory>
#include <vector>
#include <QThread>
#include <QApplication>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Redispatch.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{


void dispatch_to_main_thread(std::function<void()> lambda){
    QMetaObject::invokeMethod(QCoreApplication::instance(), lambda);
}
void queue_on_main_thread(std::function<void()> lambda){
    QMetaObject::invokeMethod(QCoreApplication::instance(), lambda, Qt::QueuedConnection);
}


namespace{

//  AIPlaysAll: a lambda of run_on_main_thread_and_wait(), run once: by the event
//  that was queued for it, or before that by run_waiting_on_main_thread().
class WaitedTask{
public:
    WaitedTask(std::function<void()> lambda)
        : m_lambda(std::move(lambda))
    {}
    void run(){
        //  Only the main thread comes here.
        if (m_started){
            return;
        }
        m_started = true;
        m_lambda();
        std::lock_guard<Mutex> lg(m_lock);
        m_done = true;
        m_cv.notify_all();
    }
    void wait(){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait(lg, [this]{ return m_done; });
    }

private:
    std::function<void()> m_lambda;
    bool m_started = false;
    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_done = false;
};

struct WaitedTasks{
    Mutex lock;
    std::vector<std::shared_ptr<WaitedTask>> tasks;

    static WaitedTasks& instance(){
        static WaitedTasks tasks;
        return tasks;
    }
};

}


void run_on_main_thread_and_wait(std::function<void()> lambda){
    QCoreApplication* app = QCoreApplication::instance();
    if (app->thread() == QThread::currentThread()){
        lambda();
        return;
    }

    std::shared_ptr<WaitedTask> task = std::make_shared<WaitedTask>(std::move(lambda));
    WaitedTasks& waited = WaitedTasks::instance();
    {
        std::lock_guard<Mutex> lg(waited.lock);
        waited.tasks.emplace_back(task);
    }
    QMetaObject::invokeMethod(app, [task]{ task->run(); });
    task->wait();
    std::lock_guard<Mutex> lg(waited.lock);
    std::erase(waited.tasks, task);
}

void run_waiting_on_main_thread(){
    QCoreApplication* app = QCoreApplication::instance();
    if (app == nullptr || app->thread() != QThread::currentThread()){
        return;
    }
    WaitedTasks& waited = WaitedTasks::instance();
    std::vector<std::shared_ptr<WaitedTask>> tasks;
    {
        std::lock_guard<Mutex> lg(waited.lock);
        tasks = waited.tasks;
    }
    for (const std::shared_ptr<WaitedTask>& task : tasks){
        task->run();
    }
}

void run_on_object_thread_and_wait(QObject* object, std::function<void()> lambda){
    if (object->thread() == QThread::currentThread()){
        lambda();
        return;
    }

//    static int c = 0;
//    c++;

    Mutex lock;
    ConditionVariable cv;
    bool done = false;
//    cout << c << ": " << "Invoking..." << endl;
    QMetaObject::invokeMethod(object, [&]{
//        cout << c << ": " << "Running Lambda..." << endl;
        lambda();
//        cout << c << ": " << "Running Lambda... Done" << endl;
        std::lock_guard<Mutex> lg(lock);
        done = true;
        cv.notify_all();
    });
//    cout << c << ": " << "Invoking... Done" << endl;
    std::unique_lock<Mutex> lg(lock);
//    cout << c << ": " << "Waiting..." << endl;
    cv.wait(lg, [&]{ return done; });
}




}

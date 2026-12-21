/*  Null Controller
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_Controllers_NullController_H
#define PokemonAutomation_Controllers_NullController_H

#include "Common/Cpp/Concurrency/SpinLock.h"
#include "ControllerDescriptor.h"
//#include "ControllerConnection.h"

namespace PokemonAutomation{



std::unique_ptr<ControllerDescriptor> null_controller_descriptor();



#if 0
class NullControllerDescriptor : public UiState<const NullControllerDescriptor&, ControllerDescriptor>{
public:
    static constexpr ControllerInterface INTERFACE_NAME = ControllerInterface::None;

public:
    NullControllerDescriptor()
        : UiState<const NullControllerDescriptor&, ControllerDescriptor>(ControllerInterface::None)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override;
    virtual std::string display_name() const override;
    virtual JsonValue to_json() const override;
    virtual void load_json(const JsonValue& json) override;

    virtual std::unique_ptr<ControllerConnection> open_connection(Logger& logger) const override;
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger,
        ControllerConnection& connection,
        ControllerType controller_type
    ) const override;
};
#endif



class NullController final : public AbstractController{
public:
    static const char NAME[];

    NullController(Logger& logger)
        : m_logger(logger)
    {}

    virtual Logger& logger() override{
        return m_logger;
    }

    virtual const char* name() override{
        return NAME;
    }
    virtual ControllerClass controller_class() const noexcept override{
        return ControllerClass::None;
    }
    virtual ControllerPerformanceClass performance_class() const override{
        return ControllerPerformanceClass::Unknown;
    }
    virtual Milliseconds ticksize() const override{
        return Milliseconds(0);
    }
    virtual Milliseconds cooldown() const override{
        return Milliseconds(0);
    }
    virtual Milliseconds timing_variation() const override{
        return Milliseconds(0);
    }
    virtual bool atomic_multibutton() const override{
        return true;
    }
    virtual bool is_ready() const override{
        return false;
    }

    //  AIPlaysAll: why there is no controller (ControllerSession::
    //  why_no_controller()), for the message of throw_bad_cast().
    void set_reason(std::string reason){
        WriteSpinLock lg(m_reason_lock);
        m_reason = std::move(reason);
    }
    std::string reason() const{
        ReadSpinLock lg(m_reason_lock);
        return m_reason;
    }

    virtual void cancel_all_commands() override{}
    virtual void replace_on_next_command() override{}
    virtual bool cancel_all_and_wait(Milliseconds timeout) override{
        return false;
    }
    virtual void wait_for_all(Cancellable* cancellable) override{}
    virtual void issue_barrier(Cancellable* cancellable) override{}
    virtual void issue_nop(Cancellable* cancellable, Milliseconds duration) override{}


private:
    Logger& m_logger;
    mutable SpinLock m_reason_lock;
    std::string m_reason;
};









}
#endif

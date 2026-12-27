/*  PABotBase2 Connection
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_Controllers_PABotBase2_Connection_H
#define PokemonAutomation_Controllers_PABotBase2_Connection_H

#include <memory>
#include "Controllers/ControllerConnection.h"
#include "PABotBase2_DeviceHandle.h"

namespace PokemonAutomation{
namespace PABotBase2{


class Connection : public ControllerConnection{
public:
    PABotBase2::DeviceHandle& device(){
        return *m_device;
    }
    MessageLogger& message_logger(){
        return m_device->message_logger();
    }

    virtual void try_set_controller_type(
        ControllerType controller_type,
        bool clear_settings
    ) noexcept override;

    virtual ButtonProgress button_progress() const override;

    //  AIPlaysAll: the board gets the type "None" (AIPlaysAll_LetGo.h).
    virtual bool let_go() noexcept override;

    void auto_select_controller_from_boot();

    //  AIPlaysAll: the board has the type "None" since let_go(), and gets the one
    //  that it had. Before the connection is ready. False: it is something
    //  already (it lost its power since), or it cannot be that.
    bool take_back(ControllerType controller_type);


private:
    void run_preconnect_configure(ControllerType controller_type);


protected:
    std::unique_ptr<PABotBase2::DeviceHandle> m_device;
};



}
}
#endif

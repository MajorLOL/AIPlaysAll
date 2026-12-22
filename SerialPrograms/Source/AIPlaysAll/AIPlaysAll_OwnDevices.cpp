/*  AIPlaysAll Own Devices: what this installation uses
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QCameraDevice>
#include <QDateTime>
#include "CommonFramework/VideoPipeline/Backends/MediaServicesQt6.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OwnDevices.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{
void add(std::vector<std::string>& list, const std::string& item){
    if (!item.empty() && std::find(list.begin(), list.end(), item) == list.end()){
        list.push_back(item);
    }
}
}


OwnDevices own_devices(){
    OwnDevices own;
    const bool phone = current_console_code() == "mobile";

    const std::vector<InstanceInfo> installations =
        InstanceRegistry(shared_base_path()).list(QDateTime::currentMSecsSinceEpoch(), false);

    //  The phone.
    for (const PortInfo& port : find_ports()){
        if (is_phone_port(port) && phone_port_user(installations).here){
            add(own.boards, board_port_name(port.name).toStdString());
        }
    }

    //  The boards.
    for (const QString& port : CardClaim::held_board_ports()){
        add(own.boards, port.toStdString());
    }
    if (!phone){
        QString port = own_board_port();
        if (port.isEmpty()){
            port = setup_board_port();
            if (!port.isEmpty()){
                const PortUser user = board_port_user(port, installations);
                if (!user.text.isEmpty() && !user.here){
                    port.clear();
                }
            }
        }
        add(own.boards, port.toStdString());
    }

    //  The capture cards.
    std::vector<SetupCard> cards;
    const QList<QCameraDevice> cameras = GlobalMediaServices::instance().get_all_cameras_blocking();
    for (const QByteArray& id : CardClaim::held_cards()){
        SetupCard card{id.toStdString(), std::string()};
        for (const QCameraDevice& camera : cameras){
            if (camera.id() == id){
                card.name = camera.description().toStdString();
            }
        }
        cards.push_back(std::move(card));
    }
    if (!phone){
        const QByteArray chosen = setup_card_id();
        //  Also when it is not plugged in: its line in the table stays.
        add(own.cards, chosen.toStdString());
        SetupCard card = setup_capture_card();
        const QByteArray id = QByteArray::fromStdString(card.id);
        if (!id.isEmpty() && (id == chosen || !CardClaim::other_holder(id).held)){
            cards.push_back(std::move(card));
        }
    }

    //  And their sound.
    for (const SetupCard& card : cards){
        add(own.cards, card.id);
        add(own.sounds, card_audio_id(card));
    }
    return own;
}


}
}

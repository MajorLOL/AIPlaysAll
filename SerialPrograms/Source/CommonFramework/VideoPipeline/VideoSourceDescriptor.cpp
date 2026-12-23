/*  Video Source Descriptor
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "VideoSourceDescriptor.h"
#include "Sources/VideoSource_StillImage.h"
#include "Sources/VideoSource_Camera.h"
#include "Sources/VideoSource_Null.h"
#include "Sources/VideoSource_MgbaLink.h"
#include "AIPlaysAll/AIPlaysAll_WindowVideo.h"

namespace PokemonAutomation{



std::shared_ptr<const VideoSourceDescriptor> VideoSourceDescriptor::from_json(VideoSourceType type, const JsonValue& json){
    switch (type){
    case VideoSourceType::StillImage:
        return VideoSourceDescriptor_StillImage::from_json(json);
    case VideoSourceType::Camera:
        return VideoSourceDescriptor_Camera::from_json(json);
    //  AIPlaysAll: the emulator mGBA, apart and built in.
    case VideoSourceType::MgbaLink:
        return VideoSourceDescriptor_MgbaLink::from_json(json);
    case VideoSourceType::MgbaBuiltIn:
        return VideoSourceDescriptor_MgbaBuiltIn::from_json(json);
    //  AIPlaysAll: a window on this computer.
    case VideoSourceType::Window:
        return AIPlaysAll::VideoSourceDescriptor_Window::from_json(json);
    default:
        return std::make_shared<const VideoSourceDescriptor_Null>();
    }
}



}

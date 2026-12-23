/*  AIPlaysAll Text Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QByteArray>
#include <QResource>
#include <QString>
#include "AIPlaysAll_TextFinder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const TEXT_FINDER_NAME = "PP-OCRv6_tiny_det.onnx";


std::string_view text_finder_model(){
    static const QResource resource(QStringLiteral(":/aiplaysall/") + TEXT_FINDER_NAME);
    if (!resource.isValid()){
        return {};
    }
    //  Not compressed (aiplaysall.qrc), so the bytes can be used where they are.
    if (resource.compressionAlgorithm() == QResource::NoCompression){
        return std::string_view(reinterpret_cast<const char*>(resource.data()), (size_t)resource.size());
    }
    static const QByteArray data = resource.uncompressedData();
    return std::string_view(data.constData(), (size_t)data.size());
}

bool replaces_download(const std::string& resource_slug){
    return resource_slug == "PaddleOCRDetection" && !text_finder_model().empty();
}



}
}

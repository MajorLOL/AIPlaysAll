/*  AIPlaysAll OpenH264: Cisco's H.264 encoder on the processor (Linux)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstring>
#include <thread>
#include "AIPlaysAll_OpenH264.h"

#if defined(__linux__)
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QProcessEnvironment>
//  The headers of OpenH264 2.6 (3rdParty/OpenH264-2.6, BSD).
#include "wels/codec_api.h"
#include "wels/codec_ver.h"
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


#if defined(__linux__)

namespace{

typedef int (*CreateEncoder)(ISVCEncoder** encoder);
typedef void (*DestroyEncoder)(ISVCEncoder* encoder);
typedef void (*GetVersion)(OpenH264Version* version);

//  The answer of a library before 2.6: the same, without rPsnr in each layer.
struct LayerBefore26{
    unsigned char uiTemporalId;
    unsigned char uiSpatialId;
    unsigned char uiQualityId;
    EVideoFrameType eFrameType;
    unsigned char uiLayerType;
    int iSubSeqId;
    int iNalCount;
    int* pNalLengthInByte;
    unsigned char* pBsBuf;
};
struct FrameBefore26{
    int iLayerNum;
    LayerBefore26 sLayerInfo[MAX_LAYER_NUM_OF_FRAME];
    EVideoFrameType eFrameType;
    int iFrameSizeInBytes;
    long long uiTimeStamp;
};

struct Library{
    QLibrary library;
    CreateEncoder create = nullptr;
    DestroyEncoder destroy = nullptr;
    OpenH264Version version{};
    bool ok = false;
    QString text;   //  where and which version, or why not
};

//  The folders to look in, and the names: Cisco's binary as it is
//  downloaded ("libopenh264-2.6.0-linux64.8.so") next to the program or the
//  AppImage, then the system's library by its version.
Library* load_library(){
    Library* lib = new Library();
    QStringList files;
    QStringList folders;
    folders << QCoreApplication::applicationDirPath();
    const QString appimage = QProcessEnvironment::systemEnvironment().value("APPIMAGE");
    if (!appimage.isEmpty()){
        folders << QFileInfo(appimage).absolutePath();
    }
    for (const QString& folder : folders){
        const QStringList found = QDir(folder).entryList({"libopenh264*.so*"}, QDir::Files, QDir::Name | QDir::Reversed);
        for (const QString& name : found){
            files << QDir::cleanPath(folder + "/" + name);
        }
    }
    files << "libopenh264.so.8" << "libopenh264.so.7" << "libopenh264.so.6" << "libopenh264.so.5" << "libopenh264.so";

    QString errors;
    for (const QString& file : files){
        lib->library.setFileName(file);
        if (!lib->library.load()){
            errors += (errors.isEmpty() ? "" : "; ") + lib->library.errorString();
            continue;
        }
        lib->create = reinterpret_cast<CreateEncoder>(lib->library.resolve("WelsCreateSVCEncoder"));
        lib->destroy = reinterpret_cast<DestroyEncoder>(lib->library.resolve("WelsDestroySVCEncoder"));
        GetVersion get_version = reinterpret_cast<GetVersion>(lib->library.resolve("WelsGetCodecVersionEx"));
        if (lib->create == nullptr || lib->destroy == nullptr || get_version == nullptr){
            errors += (errors.isEmpty() ? "" : "; ") + file + " is not OpenH264";
            lib->library.unload();
            continue;
        }
        get_version(&lib->version);
        const QString version = QString("%1.%2.%3").arg(lib->version.uMajor).arg(lib->version.uMinor).arg(lib->version.uRevision);
        if (lib->version.uMajor != 2){
            errors += (errors.isEmpty() ? "" : "; ") + file + " is OpenH264 " + version + " (2.x is needed)";
            lib->library.unload();
            continue;
        }
        lib->text = version + " (" + lib->library.fileName() + ")";
        lib->ok = true;
        return lib;
    }
    lib->text = "OpenH264 is not installed (the package libopenh264-7 or openh264): " + errors;
    return lib;
}

const Library& library(){
    static Library* lib = load_library();
    return *lib;
}

//  Appends the H.264 of all layers of one answer.
template <typename Frame>
void append_layers(const Frame& frame, std::vector<uint8_t>& out){
    for (int c = 0; c < frame.iLayerNum && c < MAX_LAYER_NUM_OF_FRAME; c++){
        const auto& layer = frame.sLayerInfo[c];
        size_t bytes = 0;
        for (int n = 0; n < layer.iNalCount; n++){
            bytes += (size_t)layer.pNalLengthInByte[n];
        }
        out.insert(out.end(), layer.pBsBuf, layer.pBsBuf + bytes);
    }
}

}

struct OpenH264Encoder::Data{
    ISVCEncoder* encoder = nullptr;
    int width = 0;
    int height = 0;
    bool new_layout = true;     //  2.6 or later
    //  The answer, as big as either layout.
    std::vector<unsigned char> answer;
};

bool openh264_available(QString& text){
    const Library& lib = library();
    text = lib.text;
    return lib.ok;
}

OpenH264Encoder::~OpenH264Encoder(){
    if (m_data && m_data->encoder != nullptr){
        m_data->encoder->Uninitialize();
        library().destroy(m_data->encoder);
    }
}

std::unique_ptr<OpenH264Encoder> OpenH264Encoder::open(
    int width, int height, int fps, int kbps, int key_interval, QString& error
){
    const Library& lib = library();
    if (!lib.ok){
        error = lib.text;
        return nullptr;
    }
    std::unique_ptr<OpenH264Encoder> encoder(new OpenH264Encoder());
    encoder->m_data = std::make_unique<Data>();
    Data& data = *encoder->m_data;
    data.width = width;
    data.height = height;
    data.new_layout = lib.version.uMinor >= 6;
    data.answer.assign(std::max(sizeof(SFrameBSInfo), sizeof(FrameBefore26)), 0);

    if (lib.create(&data.encoder) != 0 || data.encoder == nullptr){
        data.encoder = nullptr;
        error = "OpenH264 made no encoder.";
        return nullptr;
    }
    //  Room for the fields of a later version at the end.
    std::vector<unsigned char> room(sizeof(SEncParamExt) + 256, 0);
    SEncParamExt& param = *reinterpret_cast<SEncParamExt*>(room.data());
    data.encoder->GetDefaultParams(&param);
    const int bps = kbps * 1000;
    //  Several slices, one thread each: up to 4 of the processor's cores.
    const unsigned cores = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
    param.iUsageType = CAMERA_VIDEO_REAL_TIME;
    param.iPicWidth = width;
    param.iPicHeight = height;
    param.iTargetBitrate = bps;
    param.iMaxBitrate = bps;
    param.iRCMode = RC_BITRATE_MODE;
    param.fMaxFrameRate = (float)fps;
    param.iTemporalLayerNum = 1;
    param.iSpatialLayerNum = 1;
    param.uiIntraPeriod = (unsigned)key_interval;
    param.eSpsPpsIdStrategy = CONSTANT_ID;
    param.bEnableFrameSkip = true;
    param.iMultipleThreadIdc = (unsigned short)cores;
    param.iEntropyCodingModeFlag = 0;
    SSpatialLayerConfig& layer = param.sSpatialLayers[0];
    layer.iVideoWidth = width;
    layer.iVideoHeight = height;
    layer.fFrameRate = (float)fps;
    layer.iSpatialBitrate = bps;
    layer.iMaxSpatialBitrate = bps;
    layer.uiProfileIdc = PRO_BASELINE;
    layer.sSliceArgument.uiSliceMode = cores > 1 ? SM_FIXEDSLCNUM_SLICE : SM_SINGLE_SLICE;
    layer.sSliceArgument.uiSliceNum = cores;
    //  BT.709, limited range (what the rest of the stream says).
    layer.bVideoSignalTypePresent = true;
    layer.uiVideoFormat = 5;    //  unspecified
    layer.bFullRange = false;
    layer.bColorDescriptionPresent = true;
    layer.uiColorPrimaries = 1;
    layer.uiTransferCharacteristics = 1;
    layer.uiColorMatrix = 1;
    const int result = data.encoder->InitializeExt(&param);
    if (result != 0){
        error = QString("OpenH264 %1 did not start (%2).").arg(lib.text).arg(result);
        return nullptr;
    }
    int format = videoFormatI420;
    data.encoder->SetOption(ENCODER_OPTION_DATAFORMAT, &format);
    return encoder;
}

bool OpenH264Encoder::encode(
    const uint8_t* y, int y_stride,
    const uint8_t* u, int u_stride,
    const uint8_t* v, int v_stride,
    int64_t time_ms,
    std::vector<uint8_t>& out, bool& key, QString& error
){
    Data& data = *m_data;
    out.clear();
    key = false;
    //  Room for the fields of a later version at the end.
    unsigned char picture_room[sizeof(SSourcePicture) + 64] = {};
    SSourcePicture& picture = *reinterpret_cast<SSourcePicture*>(picture_room);
    picture.iColorFormat = videoFormatI420;
    picture.iPicWidth = data.width;
    picture.iPicHeight = data.height;
    picture.iStride[0] = y_stride;
    picture.iStride[1] = u_stride;
    picture.iStride[2] = v_stride;
    picture.pData[0] = const_cast<unsigned char*>(y);
    picture.pData[1] = const_cast<unsigned char*>(u);
    picture.pData[2] = const_cast<unsigned char*>(v);
    picture.uiTimeStamp = time_ms;

    std::memset(data.answer.data(), 0, data.answer.size());
    const int result = data.encoder->EncodeFrame(&picture, reinterpret_cast<SFrameBSInfo*>(data.answer.data()));
    if (result != 0){
        error = QString("OpenH264: the picture was not encoded (%1).").arg(result);
        return false;
    }
    EVideoFrameType type;
    if (data.new_layout){
        const SFrameBSInfo& frame = *reinterpret_cast<const SFrameBSInfo*>(data.answer.data());
        type = frame.eFrameType;
        if (type != videoFrameTypeSkip && type != videoFrameTypeInvalid){
            append_layers(frame, out);
        }
    }else{
        const FrameBefore26& frame = *reinterpret_cast<const FrameBefore26*>(data.answer.data());
        type = frame.eFrameType;
        if (type != videoFrameTypeSkip && type != videoFrameTypeInvalid){
            append_layers(frame, out);
        }
    }
    key = type == videoFrameTypeIDR;
    return true;
}

#else

struct OpenH264Encoder::Data{};

bool openh264_available(QString& text){
    text = "OpenH264 is only used on Linux.";
    return false;
}
OpenH264Encoder::~OpenH264Encoder() = default;
std::unique_ptr<OpenH264Encoder> OpenH264Encoder::open(int, int, int, int, int, QString& error){
    error = "OpenH264 is only used on Linux.";
    return nullptr;
}
bool OpenH264Encoder::encode(
    const uint8_t*, int, const uint8_t*, int, const uint8_t*, int, int64_t,
    std::vector<uint8_t>& out, bool& key, QString& error
){
    out.clear();
    key = false;
    error = "OpenH264 is only used on Linux.";
    return false;
}

#endif


}
}

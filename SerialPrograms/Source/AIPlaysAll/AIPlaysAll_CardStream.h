/*  AIPlaysAll Card Stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The pictures of a capture card (or a camera) straight from Windows' Media
 *  Foundation: the card is opened with the type that has the size, the pixels
 *  and the pictures a second that were chosen, and each picture is handed on
 *  as it lies in Windows' memory. AIPlaysAll_CardReader.h makes Qt's frames of
 *  them, and says why this is not left to Qt's own camera.
 *
 *  Nothing of Qt in here. Outside Windows open() gives nothing.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CardStream_H
#define PokemonAutomation_AIPlaysAll_CardStream_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  How the pixels lie in a picture that needs no unpacking. OTHER: anything
//  else (MJPEG, RGB), which is not read here.
enum class CardPixels{
    OTHER,
    NV12,
    YUYV,
    UYVY,
    P010,
};
const char* card_pixels_name(CardPixels pixels);

//  One type of picture that a card can send, as Windows lists it.
struct CardType{
    CardPixels pixels = CardPixels::OTHER;
    int width = 0;
    int height = 0;
    //  Pictures a second: of the type itself, and the slowest and the fastest
    //  it can be set to. 0: Windows does not say.
    double fps = 0;
    double slowest = 0;
    double fastest = 0;
};

//  The place in "types" of the one to open for pictures of these pixels, this
//  size and "fps" pictures a second; -1: there is none. A card lists a type
//  for each rate (the Elgato HD60 X: 120, 60, 59.94, 50, 30 ... for 1080p in
//  NV12): the one whose rate is nearest, and of two alike the first.
int pick_card_type(const std::vector<CardType>& types, CardPixels pixels, int width, int height, double fps);


//  Where the planes of a picture lie, without room between the lines.
struct CardLayout{
    int planes = 0;             //  0: a size or pixels that are not read here
    int line[2] = {0, 0};       //  bytes in a line
    size_t start[2] = {0, 0};   //  from the first byte of the picture
    size_t size[2] = {0, 0};
    size_t bytes = 0;           //  of the whole picture
};
CardLayout card_layout(CardPixels pixels, int width, int height);


//  A card that is open. Destroying it closes the card: when that is done, no
//  picture is handed on any more and the card is free for another program.
//  Create and destroy it on the same thread.
class CardStream{
public:
    struct Picture{
        const uint8_t* data = nullptr;      //  Windows' own memory: gone when the call returns
        size_t bytes = 0;
        int64_t start = -1;                 //  the time in the stream, in microseconds
        int64_t end = -1;                   //  -1: Windows does not say
    };
    //  Both are called on threads of Windows, one call at a time.
    using PictureFn = std::function<void(const Picture&)>;
    //  "text": what went wrong. Nothing is handed on after it.
    using ErrorFn = std::function<void(const std::string& text)>;

    //  "device": QCameraDevice::id(), the name Windows gives the card. "said":
    //  what was opened, or why it could not be.
    static std::unique_ptr<CardStream> open(
        const std::string& device,
        CardPixels pixels, int width, int height, double fps,
        PictureFn on_picture, ErrorFn on_error,
        std::string& said
    );
    //  For the test: a film in the place of a card, as NV12, as fast as it can
    //  be read. "size": of its pictures.
    static std::unique_ptr<CardStream> open_film(
        const std::string& path,
        PictureFn on_picture, ErrorFn on_error,
        CardType& size, std::string& said
    );

    virtual ~CardStream() = default;
};


}
}
#endif

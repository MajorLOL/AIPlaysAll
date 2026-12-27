/*  AIPlaysAll AI Plays: what the program sees in Suika Game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For the tool "drop_at" (ClaudePlays_Suika.cpp): where the cloud is, and what
 *  lies in the box.
 *
 *  The cloud is not looked for by its looks. It is brought to the left wall and
 *  to the right wall once, and what is different in the two pictures is the
 *  cloud, with what hangs from it: that gives its two ends, how fast it goes,
 *  and the screen without it. From then on whatever differs from that empty
 *  screen is the cloud. So nothing has to be known of how the game draws it.
 *
 *  The fruits are told by their colour and size. The colours, the sizes and the
 *  place of the box are estimates: NO REAL PICTURE OF THE GAME was at hand when
 *  this was written, all of it was tested with drawn pictures. The AI is told
 *  that the list of fruits is a hint, and can say where the box is.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Suika_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Suika_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{
namespace ClaudePlays{
namespace Suika{


//  The inside of the box, as fractions of the picture. "top" is the line that
//  the fruits must not pass for long.
struct Box{
    double left = 0.347;
    double right = 0.653;
    double top = 0.20;
    double bottom = 0.93;

    double width() const{ return right - left; }
    double height() const{ return bottom - top; }
};

//  A part of the picture in small: the average colour of each cell.
struct Cells{
    size_t columns = 0;
    size_t rows = 0;
    //  Red, green, blue of each cell, row by row.
    std::vector<uint8_t> colors;

    bool valid() const{ return !colors.empty(); }
    const uint8_t* at(size_t column, size_t row) const{ return &colors[(row * columns + column) * 3]; }
};
//  "x" to "x + width" and so on: fractions of the picture.
Cells shrink(const ImageViewRGB32& picture, double x, double y, double width, double height, size_t columns, size_t rows);
//  The part of the cells that differ clearly, 0 to 1.
double cells_changed(const Cells& first, const Cells& second);


//  Finds the cloud.
class CloudFinder{
public:
    //  Where the cloud is looked for: the middle of the picture, down to a part
    //  of the box, for the line from the fruit to the floor.
    static Cells look(const ImageViewRGB32& picture);

    //  "left" and "right": the cloud at either wall. False: there is nothing
    //  that could be a cloud in them.
    bool learn(const Cells& left, const Cells& right);
    bool learned() const{ return m_empty.valid(); }
    void forget(){ *this = CloudFinder(); }

    //  Where the fruit under the cloud is, as a fraction of the picture's width;
    //  below 0: no cloud is seen.
    double find(const Cells& now) const;
    //  The same at the two walls.
    double leftmost() const{ return m_leftmost; }
    double rightmost() const{ return m_rightmost; }

    //  The colours of what hangs from the cloud, for find_hanging().
    struct Hanging{
        uint8_t color[3] = {};
        //  How wide it is, as a fraction of the picture's width; 0: nothing seen.
        double width = 0;
    };
    Hanging hanging(const Cells& now) const;

private:
    double cloud_middle(const Cells& now, double* width = nullptr) const;

    Cells m_empty;
    size_t m_first_row = 0;
    size_t m_last_row = 0;
    double m_cloud_width = 0;
    double m_offset = 0;
    double m_leftmost = 0;
    double m_rightmost = 0;
};


//  The kinds in their order, 1 (the cherry) to 11 (the watermelon).
const int KINDS = 11;
const char* kind_name(int kind);
//  About how wide one is, as a part of the width of the box.
double kind_size(int kind);
//  0xrrggbb, about.
uint32_t kind_color(int kind);
//  By its colour and its width as a part of the box's; 0: nothing like it.
int kind_of(const uint8_t color[3], double size);

struct Fruit{
    int kind = 0;
    //  Its middle in percent of the box: 0, 0 is the lower left corner.
    double x = 0;
    double y = 0;
    double size = 0;
};
struct BoxView{
    //  The largest first.
    std::vector<Fruit> fruits;
    //  How high the pile is in each tenth of the box, in percent of its height.
    double heights[10] = {};
    double highest = 0;
};
BoxView read_box(const ImageViewRGB32& picture, const Box& box);



}
}
}
}
#endif

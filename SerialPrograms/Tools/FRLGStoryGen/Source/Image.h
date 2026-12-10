/*  FRLG Story Generator: pictures
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A small RGBA picture with what the map pictures need from Pillow: fill,
 *  paste, rectangles, lines, ellipses, polygons, text (a 5x7 font of its
 *  own), alpha compositing, nearest-neighbor scaling, and PNG files (read:
 *  the decomp's indexed tiles.png; write: RGB, deflate-compressed). The
 *  pictures look like the Python ones, but are not the same to the pixel:
 *  Pillow draws text, circles and wide lines its own way.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Image_H
#define PokemonAutomation_FRLGStoryGen_Image_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace FRLGStoryGen{


struct Color{
    uint8_t r = 0, g = 0, b = 0, a = 255;
    Color() = default;
    constexpr Color(int r_, int g_, int b_, int a_ = 255)
        : r((uint8_t)r_), g((uint8_t)g_), b((uint8_t)b_), a((uint8_t)a_) {}
    bool operator==(const Color& x) const{ return r == x.r && g == x.g && b == x.b && a == x.a; }
};

class Image{
public:
    Image() = default;
    Image(int width, int height, Color fill = Color(0, 0, 0, 255));

    int width() const{ return m_width; }
    int height() const{ return m_height; }
    Color get(int x, int y) const{ return m_pixels[(size_t)y * m_width + x]; }
    //  Replaces the pixel (as Pillow's drawing on an RGB or RGBA picture).
    void set(int x, int y, Color c){
        if (0 <= x && x < m_width && 0 <= y && y < m_height) m_pixels[(size_t)y * m_width + x] = c;
    }

    //  Image.paste(color, (x0, y0, x1, y1)): x1, y1 not included.
    void fill(int x0, int y0, int x1, int y1, Color c);
    void paste(const Image& img, int x, int y);

    //  ImageDraw: boxes with both corners included.
    void rectangle(int x0, int y0, int x1, int y1, const Color* fill, const Color* outline = nullptr, int width = 1);
    void line(const std::vector<std::pair<int, int>>& points, Color c, int width = 1);
    void ellipse(int x0, int y0, int x1, int y1, const Color* fill, const Color* outline = nullptr, int width = 1);
    void polygon(const std::vector<std::pair<double, double>>& points, const Color* fill, const Color* outline = nullptr);
    void text(int x, int y, const std::string& s, Color c);

    //  Image.alpha_composite(this, over).
    void alpha_composite(const Image& over);
    Image scaled(int factor) const;

    //  An RGB PNG (the alpha is dropped, as convert("RGB")).
    std::string png() const;
    void save(const std::string& path) const;

private:
    int m_width = 0;
    int m_height = 0;
    std::vector<Color> m_pixels;
};

//  An indexed PNG (color type 3 or 0, 1 to 8 bits): the indices.
struct IndexedPng{
    int width = 0;
    int height = 0;
    std::vector<uint8_t> index;
    uint8_t at(int x, int y) const{ return index[(size_t)y * width + x]; }
};
IndexedPng read_indexed_png(const std::string& path);

//  zlib's inflate and deflate (the PNG's IDAT).
std::string zlib_inflate(const std::string& data);
std::string zlib_deflate(const std::string& data);


}
}
#endif

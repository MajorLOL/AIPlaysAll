/*  FRLG Story Generator: pictures
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <stdexcept>
#include "Json.h"
#include "Image.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  ----------------------------------------------------------------- inflate

namespace{

class BitReader{
public:
    explicit BitReader(const std::string& data, size_t start) : m_data(data), m_pos(start) {}
    uint32_t bits(int n){
        uint32_t out = 0;
        for (int i = 0; i < n; i++){
            out |= (uint32_t)bit() << i;
        }
        return out;
    }
    int bit(){
        if (m_pos >= m_data.size()) throw std::runtime_error("inflate: the data ends too soon");
        int b = ((uint8_t)m_data[m_pos] >> m_bit) & 1;
        if (++m_bit == 8){
            m_bit = 0;
            m_pos++;
        }
        return b;
    }
    void align(){
        if (m_bit){
            m_bit = 0;
            m_pos++;
        }
    }
    uint8_t byte(){
        if (m_pos >= m_data.size()) throw std::runtime_error("inflate: the data ends too soon");
        return (uint8_t)m_data[m_pos++];
    }

private:
    const std::string& m_data;
    size_t m_pos;
    int m_bit = 0;
};

//  A canonical Huffman code from its code lengths.
struct Huffman{
    std::vector<int> counts;    //  codes per length
    std::vector<int> symbols;   //  by code
    explicit Huffman(const std::vector<int>& lengths){
        counts.assign(16, 0);
        for (int l : lengths) counts[(size_t)l]++;
        counts[0] = 0;
        std::vector<int> offs(16, 0);
        for (int i = 1; i < 16; i++) offs[(size_t)i] = offs[(size_t)i - 1] + counts[(size_t)i - 1];
        symbols.assign(lengths.size(), 0);
        for (size_t s = 0; s < lengths.size(); s++){
            if (lengths[s]) symbols[(size_t)offs[(size_t)lengths[s]]++] = (int)s;
        }
    }
    int decode(BitReader& in) const{
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16; len++){
            code |= in.bit();
            int count = counts[(size_t)len];
            if (code - count < first) return symbols[(size_t)(index + (code - first))];
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        throw std::runtime_error("inflate: bad code");
    }
};

const int LEN_BASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const int LEN_EXTRA[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const int DIST_BASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const int DIST_EXTRA[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

std::vector<int> fixed_lit_lengths(){
    std::vector<int> l(288);
    for (int i = 0; i < 144; i++) l[(size_t)i] = 8;
    for (int i = 144; i < 256; i++) l[(size_t)i] = 9;
    for (int i = 256; i < 280; i++) l[(size_t)i] = 7;
    for (int i = 280; i < 288; i++) l[(size_t)i] = 8;
    return l;
}

}

std::string zlib_inflate(const std::string& data){
    if (data.size() < 2) throw std::runtime_error("inflate: no zlib header");
    BitReader in(data, 2);
    std::string out;
    bool last = false;
    while (!last){
        last = in.bit() != 0;
        uint32_t type = in.bits(2);
        if (type == 0){
            in.align();
            uint32_t len = in.byte() | ((uint32_t)in.byte() << 8);
            in.byte();
            in.byte();
            for (uint32_t i = 0; i < len; i++) out += (char)in.byte();
            continue;
        }
        std::vector<int> lit_len, dist_len;
        if (type == 1){
            lit_len = fixed_lit_lengths();
            dist_len.assign(30, 5);
        }else if (type == 2){
            int hlit = (int)in.bits(5) + 257, hdist = (int)in.bits(5) + 1, hclen = (int)in.bits(4) + 4;
            static const int ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            std::vector<int> cl(19, 0);
            for (int i = 0; i < hclen; i++) cl[(size_t)ORDER[i]] = (int)in.bits(3);
            Huffman clh(cl);
            std::vector<int> lengths;
            while ((int)lengths.size() < hlit + hdist){
                int sym = clh.decode(in);
                if (sym < 16){
                    lengths.push_back(sym);
                }else if (sym == 16){
                    if (lengths.empty()) throw std::runtime_error("inflate: repeat with nothing before");
                    int prev = lengths.back();
                    for (int r = 3 + (int)in.bits(2); r > 0; r--) lengths.push_back(prev);
                }else if (sym == 17){
                    for (int r = 3 + (int)in.bits(3); r > 0; r--) lengths.push_back(0);
                }else{
                    for (int r = 11 + (int)in.bits(7); r > 0; r--) lengths.push_back(0);
                }
            }
            lit_len.assign(lengths.begin(), lengths.begin() + hlit);
            dist_len.assign(lengths.begin() + hlit, lengths.begin() + hlit + hdist);
        }else{
            throw std::runtime_error("inflate: bad block type");
        }
        Huffman lit(lit_len), dist(dist_len);
        while (true){
            int sym = lit.decode(in);
            if (sym < 256){
                out += (char)sym;
            }else if (sym == 256){
                break;
            }else{
                sym -= 257;
                if (sym >= 29) throw std::runtime_error("inflate: bad length");
                int len = LEN_BASE[sym] + (int)in.bits(LEN_EXTRA[sym]);
                int ds = dist.decode(in);
                if (ds >= 30) throw std::runtime_error("inflate: bad distance");
                size_t d = (size_t)DIST_BASE[ds] + in.bits(DIST_EXTRA[ds]);
                if (d > out.size()) throw std::runtime_error("inflate: distance too far");
                size_t from = out.size() - d;
                for (int i = 0; i < len; i++) out += out[from + (size_t)i];
            }
        }
    }
    return out;
}


//  ----------------------------------------------------------------- deflate

namespace{

class BitWriter{
public:
    void bits(uint32_t value, int n){
        for (int i = 0; i < n; i++){
            m_acc |= ((value >> i) & 1u) << m_n;
            if (++m_n == 8){
                out += (char)m_acc;
                m_acc = 0;
                m_n = 0;
            }
        }
    }
    //  A Huffman code, most significant bit first.
    void code(uint32_t code, int n){
        for (int i = n - 1; i >= 0; i--) bits((code >> i) & 1u, 1);
    }
    void flush(){
        if (m_n){
            out += (char)m_acc;
            m_acc = 0;
            m_n = 0;
        }
    }
    std::string out;
private:
    uint32_t m_acc = 0;
    int m_n = 0;
};

void fixed_literal(BitWriter& w, int sym){
    if (sym < 144) w.code(0x30 + (uint32_t)sym, 8);
    else if (sym < 256) w.code(0x190 + (uint32_t)(sym - 144), 9);
    else if (sym < 280) w.code((uint32_t)(sym - 256), 7);
    else w.code(0xc0 + (uint32_t)(sym - 280), 8);
}
void fixed_match(BitWriter& w, int len, int dist){
    int li = 28;
    while (LEN_BASE[li] > len) li--;
    fixed_literal(w, 257 + li);
    w.bits((uint32_t)(len - LEN_BASE[li]), LEN_EXTRA[li]);
    int di = 29;
    while (DIST_BASE[di] > dist) di--;
    w.code((uint32_t)di, 5);
    w.bits((uint32_t)(dist - DIST_BASE[di]), DIST_EXTRA[di]);
}

uint32_t adler32(const std::string& s){
    uint32_t a = 1, b = 0;
    for (char c : s){
        a = (a + (uint8_t)c) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

}

//  One block with the fixed codes; LZ77 over a 32 KiB window, hash chains.
std::string zlib_deflate(const std::string& data){
    BitWriter w;
    w.out += (char)0x78;
    w.out += (char)0x01;
    w.bits(1, 1);
    w.bits(1, 2);
    const size_t WINDOW = 32768;
    const int HASH = 1 << 15;
    std::vector<int64_t> head((size_t)HASH, -1);
    std::vector<int64_t> prev(data.size(), -1);
    auto hash = [&](size_t i){
        return (((uint32_t)(uint8_t)data[i] << 10) ^ ((uint32_t)(uint8_t)data[i + 1] << 5) ^ (uint8_t)data[i + 2]) & (uint32_t)(HASH - 1);
    };
    auto insert = [&](size_t i){
        if (i + 2 < data.size()){
            uint32_t h = hash(i);
            prev[i] = head[h];
            head[h] = (int64_t)i;
        }
    };
    size_t i = 0;
    while (i < data.size()){
        int best_len = 0;
        size_t best_dist = 0;
        if (i + 2 < data.size()){
            int64_t cand = head[hash(i)];
            int chain = 128;
            size_t max_len = std::min<size_t>(258, data.size() - i);
            while (cand >= 0 && i - (size_t)cand <= WINDOW && chain-- > 0){
                size_t c = (size_t)cand;
                size_t l = 0;
                while (l < max_len && data[c + l] == data[i + l]) l++;
                if ((int)l > best_len){
                    best_len = (int)l;
                    best_dist = i - c;
                    if (l == max_len) break;
                }
                cand = prev[c];
            }
        }
        if (best_len >= 3){
            fixed_match(w, best_len, (int)best_dist);
            for (int k = 0; k < best_len; k++) insert(i + (size_t)k);
            i += (size_t)best_len;
        }else{
            fixed_literal(w, (uint8_t)data[i]);
            insert(i);
            i++;
        }
    }
    fixed_literal(w, 256);
    w.flush();
    uint32_t a = adler32(data);
    for (int s = 24; s >= 0; s -= 8) w.out += (char)((a >> s) & 0xff);
    return w.out;
}


//  ------------------------------------------------------------------- PNG

namespace{

uint32_t crc32(const std::string& s){
    static const std::array<uint32_t, 256> table = [](){
        std::array<uint32_t, 256> t{};
        for (uint32_t n = 0; n < 256; n++){
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            t[n] = c;
        }
        return t;
    }();
    uint32_t c = 0xffffffffu;
    for (char ch : s) c = table[(c ^ (uint8_t)ch) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}
void be32(std::string& out, uint32_t v){
    for (int s = 24; s >= 0; s -= 8) out += (char)((v >> s) & 0xff);
}
uint32_t read_be32(const std::string& s, size_t p){
    return ((uint32_t)(uint8_t)s[p] << 24) | ((uint32_t)(uint8_t)s[p + 1] << 16) | ((uint32_t)(uint8_t)s[p + 2] << 8) | (uint8_t)s[p + 3];
}
void chunk(std::string& out, const char* type, const std::string& data){
    be32(out, (uint32_t)data.size());
    std::string body = std::string(type, 4) + data;
    out += body;
    be32(out, crc32(body));
}
int paeth(int a, int b, int c){
    int p = a + b - c;
    int pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

}

IndexedPng read_indexed_png(const std::string& path){
    std::string f = read_file(path);
    if (f.size() < 8 || f.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0) throw std::runtime_error("Not a PNG: " + path);
    IndexedPng img;
    int depth = 0, type = 0;
    std::string idat;
    for (size_t p = 8; p + 8 <= f.size();){
        uint32_t len = read_be32(f, p);
        std::string kind = f.substr(p + 4, 4);
        std::string data = f.substr(p + 8, len);
        p += 12 + (size_t)len;
        if (kind == "IHDR"){
            img.width = (int)read_be32(data, 0);
            img.height = (int)read_be32(data, 4);
            depth = (uint8_t)data[8];
            type = (uint8_t)data[9];
            if ((type != 3 && type != 0) || depth > 8 || (uint8_t)data[12] != 0){
                throw std::runtime_error("Only indexed or gray PNGs of up to 8 bits, not interlaced: " + path);
            }
        }else if (kind == "IDAT"){
            idat += data;
        }else if (kind == "IEND"){
            break;
        }
    }
    std::string raw = zlib_inflate(idat);
    size_t stride = ((size_t)img.width * depth + 7) / 8;
    size_t bpp = 1;
    std::vector<uint8_t> prior(stride, 0), row(stride);
    img.index.resize((size_t)img.width * img.height);
    for (int y = 0; y < img.height; y++){
        size_t base = (size_t)y * (stride + 1);
        if (base + stride + 1 > raw.size()) throw std::runtime_error("PNG data too short: " + path);
        int filter = (uint8_t)raw[base];
        for (size_t x = 0; x < stride; x++){
            int cur = (uint8_t)raw[base + 1 + x];
            int a = x >= bpp ? row[x - bpp] : 0;
            int b = prior[x];
            int c = x >= bpp ? prior[x - bpp] : 0;
            switch (filter){
            case 1: cur += a; break;
            case 2: cur += b; break;
            case 3: cur += (a + b) / 2; break;
            case 4: cur += paeth(a, b, c); break;
            }
            row[x] = (uint8_t)cur;
        }
        for (int x = 0; x < img.width; x++){
            size_t bit = (size_t)x * depth;
            int v = (row[bit / 8] >> (8 - depth - (int)(bit % 8))) & ((1 << depth) - 1);
            img.index[(size_t)y * img.width + x] = (uint8_t)v;
        }
        prior = row;
    }
    return img;
}

std::string Image::png() const{
    std::string out = "\x89PNG\r\n\x1a\n";
    //  A picture with at most 256 colors (the plans: all of them) is written
    //  with a palette: a third of the bytes, and smaller files.
    std::map<uint32_t, uint8_t> palette;
    for (const Color& c : m_pixels){
        uint32_t key = ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
        if (palette.count(key)) continue;
        if (palette.size() == 256){
            palette.clear();
            break;
        }
        palette.emplace(key, (uint8_t)0);
    }
    const bool indexed = !palette.empty();
    std::string plte;
    if (indexed){
        uint8_t n = 0;
        for (auto& kv : palette){
            kv.second = n++;
            plte += (char)(kv.first >> 16);
            plte += (char)((kv.first >> 8) & 0xFF);
            plte += (char)(kv.first & 0xFF);
        }
    }
    const size_t bpp = indexed ? 1 : 3;
    std::string ihdr;
    be32(ihdr, (uint32_t)m_width);
    be32(ihdr, (uint32_t)m_height);
    ihdr += (char)8;
    ihdr += (char)(indexed ? 3 : 2);
    ihdr += std::string(3, '\0');
    chunk(out, "IHDR", ihdr);
    if (indexed){
        chunk(out, "PLTE", plte);
    }
    size_t stride = (size_t)m_width * bpp;
    std::vector<uint8_t> prior(stride, 0), row(stride);
    std::string raw;
    raw.reserve((stride + 1) * (size_t)m_height);
    std::string best, trial(stride, '\0');
    for (int y = 0; y < m_height; y++){
        for (int x = 0; x < m_width; x++){
            Color c = get(x, y);
            if (indexed){
                row[(size_t)x] = palette[((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b];
            }else{
                row[(size_t)x * 3] = c.r;
                row[(size_t)x * 3 + 1] = c.g;
                row[(size_t)x * 3 + 2] = c.b;
            }
        }
        //  The filter with the smallest sum (as zlib's users usually do); none
        //  for a palette (the indices are not amounts).
        long best_sum = -1;
        int best_filter = 0;
        for (int filter = 0; filter < (indexed ? 1 : 5); filter++){
            long sum = 0;
            for (size_t x = 0; x < stride; x++){
                int a = x >= bpp ? row[x - bpp] : 0;
                int b = prior[x];
                int c = x >= bpp ? prior[x - bpp] : 0;
                int p = filter == 0 ? 0 : filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) / 2 : paeth(a, b, c);
                uint8_t v = (uint8_t)(row[x] - p);
                trial[x] = (char)v;
                sum += v < 128 ? v : 256 - v;
            }
            if (best_sum < 0 || sum < best_sum){
                best_sum = sum;
                best_filter = filter;
                best = trial;
            }
        }
        raw += (char)best_filter;
        raw += best;
        prior = row;
    }
    chunk(out, "IDAT", zlib_deflate(raw));
    chunk(out, "IEND", "");
    return out;
}

void Image::save(const std::string& path) const{
    std::ofstream f(path, std::ios::binary);
    f << png();
    if (!f) throw std::runtime_error("Cannot write " + path);
}


//  --------------------------------------------------------------- drawing

Image::Image(int width, int height, Color fill)
    : m_width(width), m_height(height), m_pixels((size_t)width * height, fill)
{}

void Image::fill(int x0, int y0, int x1, int y1, Color c){
    for (int y = std::max(0, y0); y < std::min(m_height, y1); y++){
        for (int x = std::max(0, x0); x < std::min(m_width, x1); x++){
            m_pixels[(size_t)y * m_width + x] = c;
        }
    }
}
void Image::paste(const Image& img, int x, int y){
    for (int j = 0; j < img.m_height; j++){
        for (int i = 0; i < img.m_width; i++){
            set(x + i, y + j, img.get(i, j));
        }
    }
}
void Image::rectangle(int x0, int y0, int x1, int y1, const Color* fill_color, const Color* outline, int width){
    if (fill_color) fill(x0, y0, x1 + 1, y1 + 1, *fill_color);
    if (outline){
        for (int k = 0; k < width; k++){
            int a = x0 + k, b = y0 + k, c = x1 - k, d = y1 - k;
            if (a > c || b > d) break;
            fill(a, b, c + 1, b + 1, *outline);
            fill(a, d, c + 1, d + 1, *outline);
            fill(a, b, a + 1, d + 1, *outline);
            fill(c, b, c + 1, d + 1, *outline);
        }
    }
}
void Image::line(const std::vector<std::pair<int, int>>& points, Color c, int width){
    for (size_t k = 0; k + 1 < points.size(); k++){
        int x0 = points[k].first, y0 = points[k].second;
        int x1 = points[k + 1].first, y1 = points[k + 1].second;
        if (width <= 1){
            //  Bresenham.
            int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
            int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
            int err = dx + dy;
            while (true){
                set(x0, y0, c);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * err;
                if (e2 >= dy){
                    err += dy;
                    x0 += sx;
                }
                if (e2 <= dx){
                    err += dx;
                    y0 += sy;
                }
            }
            continue;
        }
        //  A wide line: the rectangle around the segment.
        double len = std::hypot(x1 - x0, y1 - y0);
        if (len == 0){
            fill(x0 - width / 2, y0 - width / 2, x0 - width / 2 + width, y0 - width / 2 + width, c);
            continue;
        }
        double nx = -(y1 - y0) / len * width / 2.0, ny = (x1 - x0) / len * width / 2.0;
        polygon({{x0 + 0.5 + nx, y0 + 0.5 + ny}, {x1 + 0.5 + nx, y1 + 0.5 + ny},
                 {x1 + 0.5 - nx, y1 + 0.5 - ny}, {x0 + 0.5 - nx, y0 + 0.5 - ny}}, &c);
    }
}
void Image::ellipse(int x0, int y0, int x1, int y1, const Color* fill_color, const Color* outline, int width){
    double cx = (x0 + x1 + 1) / 2.0, cy = (y0 + y1 + 1) / 2.0;
    double rx = (x1 - x0 + 1) / 2.0, ry = (y1 - y0 + 1) / 2.0;
    auto inside = [&](int x, int y, double shrink){
        double a = rx - shrink, b = ry - shrink;
        if (a <= 0 || b <= 0) return false;
        double u = (x + 0.5 - cx) / a, v = (y + 0.5 - cy) / b;
        return u * u + v * v <= 1.0;
    };
    for (int y = y0; y <= y1; y++){
        for (int x = x0; x <= x1; x++){
            if (!inside(x, y, 0)) continue;
            bool edge = outline && !inside(x, y, width);
            if (edge){
                set(x, y, *outline);
            }else if (fill_color){
                set(x, y, *fill_color);
            }
        }
    }
}
void Image::polygon(const std::vector<std::pair<double, double>>& points, const Color* fill_color, const Color* outline){
    if (points.size() < 3) return;
    if (fill_color){
        double ymin = points[0].second, ymax = ymin;
        for (const auto& p : points){
            ymin = std::min(ymin, p.second);
            ymax = std::max(ymax, p.second);
        }
        for (int y = (int)std::floor(ymin); y <= (int)std::ceil(ymax); y++){
            double sy = y + 0.5;
            std::vector<double> xs;
            for (size_t i = 0; i < points.size(); i++){
                auto a = points[i], b = points[(i + 1) % points.size()];
                if ((a.second <= sy && b.second > sy) || (b.second <= sy && a.second > sy)){
                    xs.push_back(a.first + (sy - a.second) * (b.first - a.first) / (b.second - a.second));
                }
            }
            std::sort(xs.begin(), xs.end());
            for (size_t i = 0; i + 1 < xs.size(); i += 2){
                for (int x = (int)std::ceil(xs[i] - 0.5); x + 0.5 <= xs[i + 1]; x++){
                    set(x, y, *fill_color);
                }
            }
        }
    }
    if (outline){
        for (size_t i = 0; i < points.size(); i++){
            auto a = points[i], b = points[(i + 1) % points.size()];
            line({{(int)std::lround(a.first), (int)std::lround(a.second)}, {(int)std::lround(b.first), (int)std::lround(b.second)}}, *outline);
        }
    }
}

namespace{
//  A 5x7 font of its own for ASCII 32 to 126: 7 rows, 5 bits each.
const uint8_t FONT[95][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   //  ' '
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},   //  '!'
    {0x0a, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00},   //  '"'
    {0x0a, 0x1f, 0x0a, 0x0a, 0x0a, 0x1f, 0x0a},   //  '#'
    {0x04, 0x0f, 0x14, 0x0e, 0x05, 0x1e, 0x04},   //  '$'
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03},   //  '%'
    {0x0c, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0d},   //  '&'
    {0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00},   //  '''
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02},   //  '('
    {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},   //  ')'
    {0x00, 0x04, 0x15, 0x0e, 0x15, 0x04, 0x00},   //  '*'
    {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00},   //  '+'
    {0x00, 0x00, 0x00, 0x00, 0x06, 0x04, 0x08},   //  ','
    {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00},   //  '-'
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c},   //  '.'
    {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00},   //  '/'
    {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e},   //  '0'
    {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e},   //  '1'
    {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f},   //  '2'
    {0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e},   //  '3'
    {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02},   //  '4'
    {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e},   //  '5'
    {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e},   //  '6'
    {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},   //  '7'
    {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e},   //  '8'
    {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c},   //  '9'
    {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x0c, 0x00},   //  ':'
    {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x04, 0x08},   //  ';'
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02},   //  '<'
    {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00},   //  '='
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08},   //  '>'
    {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},   //  '?'
    {0x0e, 0x11, 0x01, 0x0d, 0x15, 0x15, 0x0e},   //  '@'
    {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},   //  'A'
    {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e},   //  'B'
    {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e},   //  'C'
    {0x1c, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1c},   //  'D'
    {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},   //  'E'
    {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10},   //  'F'
    {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f},   //  'G'
    {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},   //  'H'
    {0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},   //  'I'
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c},   //  'J'
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},   //  'K'
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},   //  'L'
    {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11},   //  'M'
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},   //  'N'
    {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},   //  'O'
    {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10},   //  'P'
    {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d},   //  'Q'
    {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},   //  'R'
    {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},   //  'S'
    {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},   //  'T'
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},   //  'U'
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04},   //  'V'
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a},   //  'W'
    {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11},   //  'X'
    {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04},   //  'Y'
    {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f},   //  'Z'
    {0x0e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0e},   //  '['
    {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00},   //  backslash
    {0x0e, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0e},   //  ']'
    {0x04, 0x0a, 0x11, 0x00, 0x00, 0x00, 0x00},   //  '^'
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f},   //  '_'
    {0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00},   //  '`'
    {0x00, 0x00, 0x0e, 0x01, 0x0f, 0x11, 0x0f},   //  'a'
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1e},   //  'b'
    {0x00, 0x00, 0x0e, 0x10, 0x10, 0x11, 0x0e},   //  'c'
    {0x01, 0x01, 0x0d, 0x13, 0x11, 0x11, 0x0f},   //  'd'
    {0x00, 0x00, 0x0e, 0x11, 0x1f, 0x10, 0x0e},   //  'e'
    {0x06, 0x09, 0x08, 0x1c, 0x08, 0x08, 0x08},   //  'f'
    {0x0f, 0x11, 0x11, 0x11, 0x0f, 0x01, 0x0e},   //  'g' (2 rows lower)
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11},   //  'h'
    {0x04, 0x00, 0x0c, 0x04, 0x04, 0x04, 0x0e},   //  'i'
    {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0c},   //  'j'
    {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},   //  'k'
    {0x0c, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e},   //  'l'
    {0x00, 0x00, 0x1a, 0x15, 0x15, 0x11, 0x11},   //  'm'
    {0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11},   //  'n'
    {0x00, 0x00, 0x0e, 0x11, 0x11, 0x11, 0x0e},   //  'o'
    {0x1e, 0x11, 0x11, 0x11, 0x1e, 0x10, 0x10},   //  'p' (2 rows lower)
    {0x0d, 0x13, 0x11, 0x13, 0x0d, 0x01, 0x01},   //  'q' (2 rows lower)
    {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10},   //  'r'
    {0x00, 0x00, 0x0e, 0x10, 0x0e, 0x01, 0x1e},   //  's'
    {0x08, 0x08, 0x1c, 0x08, 0x08, 0x09, 0x06},   //  't'
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0d},   //  'u'
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x0a, 0x04},   //  'v'
    {0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0a},   //  'w'
    {0x00, 0x00, 0x11, 0x0a, 0x04, 0x0a, 0x11},   //  'x'
    {0x11, 0x11, 0x11, 0x11, 0x0f, 0x01, 0x0e},   //  'y' (2 rows lower)
    {0x00, 0x00, 0x1f, 0x02, 0x04, 0x08, 0x1f},   //  'z'
    {0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02},   //  '{'
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},   //  '|'
    {0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08},   //  '}'
    {0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00},   //  '~'
};
}

void Image::text(int x, int y, const std::string& s, Color c){
    int cx = x;
    for (char ch : s){
        int i = (uint8_t)ch - 32;
        if (i < 0 || i >= 95) i = '?' - 32;
        //  g, p, q and y hang 2 rows below the line.
        int drop = (ch == 'g' || ch == 'p' || ch == 'q' || ch == 'y') ? 2 : 0;
        for (int row = 0; row < 7; row++){
            for (int col = 0; col < 5; col++){
                if (FONT[i][row] & (0x10 >> col)) set(cx + col, y + 2 + drop + row, c);
            }
        }
        cx += 6;
    }
}

void Image::alpha_composite(const Image& over){
    for (size_t i = 0; i < m_pixels.size() && i < over.m_pixels.size(); i++){
        Color o = over.m_pixels[i];
        if (o.a == 0) continue;
        Color& b = m_pixels[i];
        int oa = o.a, ba = b.a;
        int outa = oa + ba * (255 - oa) / 255;
        if (outa == 0){
            b = Color(0, 0, 0, 0);
            continue;
        }
        auto mix = [&](int oc, int bc){
            return (oc * oa * 255 + bc * ba * (255 - oa) + outa * 255 / 2) / (outa * 255);
        };
        b = Color(mix(o.r, b.r), mix(o.g, b.g), mix(o.b, b.b), outa);
    }
}

Image Image::scaled(int factor) const{
    Image out(m_width * factor, m_height * factor);
    for (int y = 0; y < out.m_height; y++){
        for (int x = 0; x < out.m_width; x++){
            out.m_pixels[(size_t)y * out.m_width + x] = get(x / factor, y / factor);
        }
    }
    return out;
}


}
}

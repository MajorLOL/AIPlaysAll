/*  AIPlaysAll AI Plays: what the program sees in Suika Game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_Suika.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Suika{


Cells shrink(const ImageViewRGB32& picture, double x, double y, double width, double height, size_t columns, size_t rows){
    Cells cells;
    if (!picture || columns == 0 || rows == 0){
        return cells;
    }
    cells.columns = columns;
    cells.rows = rows;
    cells.colors.resize(columns * rows * 3);
    const double picture_width = (double)picture.width();
    const double picture_height = (double)picture.height();
    //  The pixels of a cell; one at least, inside the picture.
    const auto span = [](double begin, double size, size_t index, size_t count, double pixels, size_t limit){
        const double first = (begin + size * (double)index / (double)count) * pixels;
        const double second = (begin + size * (double)(index + 1) / (double)count) * pixels;
        const size_t start = (size_t)std::clamp(first, 0.0, (double)(limit - 1));
        const size_t stop = std::clamp((size_t)std::max(second, 0.0), start + 1, limit);
        return std::pair<size_t, size_t>(start, stop);
    };
    for (size_t row = 0; row < rows; row++){
        const std::pair<size_t, size_t> lines = span(y, height, row, rows, picture_height, picture.height());
        for (size_t column = 0; column < columns; column++){
            const std::pair<size_t, size_t> points = span(x, width, column, columns, picture_width, picture.width());
            uint32_t red = 0;
            uint32_t green = 0;
            uint32_t blue = 0;
            uint32_t count = 0;
            for (size_t line = lines.first; line < lines.second; line++){
                for (size_t point = points.first; point < points.second; point++){
                    const uint32_t pixel = picture.pixel(point, line);
                    red += (pixel >> 16) & 0xff;
                    green += (pixel >> 8) & 0xff;
                    blue += pixel & 0xff;
                    count++;
                }
            }
            uint8_t* cell = &cells.colors[(row * columns + column) * 3];
            cell[0] = (uint8_t)(red / count);
            cell[1] = (uint8_t)(green / count);
            cell[2] = (uint8_t)(blue / count);
        }
    }
    return cells;
}

namespace{

//  How far two colours are from each other: their largest channel.
int apart(const uint8_t* first, const uint8_t* second){
    return std::max({
        std::abs((int)first[0] - (int)second[0]),
        std::abs((int)first[1] - (int)second[1]),
        std::abs((int)first[2] - (int)second[2]),
    });
}
//  More than the noise of a capture card.
const int CLEARLY = 26;

}   //  namespace

double cells_changed(const Cells& first, const Cells& second){
    if (!first.valid() || first.columns != second.columns || first.rows != second.rows){
        return 1;
    }
    size_t changed = 0;
    for (size_t row = 0; row < first.rows; row++){
        for (size_t column = 0; column < first.columns; column++){
            changed += apart(first.at(column, row), second.at(column, row)) > CLEARLY ? 1 : 0;
        }
    }
    return (double)changed / (double)(first.columns * first.rows);
}



//
//  The cloud.
//

namespace{

//  Where it is looked for.
const double CLOUD_X = 0.22;
const double CLOUD_WIDTH = 0.56;
const double CLOUD_HEIGHT = 0.50;
const size_t CLOUD_COLUMNS = 280;
const size_t CLOUD_ROWS = 100;

double column_x(double column){
    return CLOUD_X + CLOUD_WIDTH * (column + 0.5) / (double)CLOUD_COLUMNS;
}

}   //  namespace

Cells CloudFinder::look(const ImageViewRGB32& picture){
    return shrink(picture, CLOUD_X, 0, CLOUD_WIDTH, CLOUD_HEIGHT, CLOUD_COLUMNS, CLOUD_ROWS);
}

bool CloudFinder::learn(const Cells& left, const Cells& right){
    forget();
    if (!left.valid() || left.columns != CLOUD_COLUMNS || left.rows != CLOUD_ROWS ||
        right.columns != left.columns || right.rows != left.rows
    ){
        return false;
    }
    //  What is different in the two: the cloud at the left and the cloud at the
    //  right. The biggest hole between them is where one half ends.
    std::vector<size_t> in_column(CLOUD_COLUMNS, 0);
    std::vector<size_t> in_row(CLOUD_ROWS, 0);
    for (size_t row = 0; row < CLOUD_ROWS; row++){
        for (size_t column = 0; column < CLOUD_COLUMNS; column++){
            if (apart(left.at(column, row), right.at(column, row)) > CLEARLY){
                in_column[column]++;
                in_row[row]++;
            }
        }
    }
    size_t hole = 0;
    size_t hole_begin = 0;
    size_t hole_end = 0;
    size_t since = CLOUD_COLUMNS;
    for (size_t column = 0; column < CLOUD_COLUMNS; column++){
        if (in_column[column] < 2){
            continue;
        }
        if (since < column && column - since > hole){
            hole = column - since;
            hole_begin = since;
            hole_end = column;
        }
        since = column;
    }
    //  (Of a box of a third of the picture the cloud goes over about half of
    //  what is looked at.)
    if (hole < CLOUD_COLUMNS / 10){
        return false;
    }
    const size_t half = (hole_begin + hole_end) / 2;

    //  The rows of the cloud: many cells of them differ. (Below it only the thin
    //  line to the floor does.)
    const size_t widest = *std::max_element(in_row.begin(), in_row.end());
    if (widest < CLOUD_COLUMNS / 20){
        return false;
    }
    size_t first = 0;
    while (first < CLOUD_ROWS && in_row[first] * 4 < widest){
        first++;
    }
    size_t last = first;
    while (last + 1 < CLOUD_ROWS && in_row[last + 1] * 4 >= widest){
        last++;
    }
    if (last < first + 2 || first > CLOUD_ROWS * 6 / 10){
        return false;
    }

    m_empty = left;
    for (size_t row = 0; row < CLOUD_ROWS; row++){
        for (size_t column = 0; column < half; column++){
            const uint8_t* cell = right.at(column, row);
            std::copy(cell, cell + 3, &m_empty.colors[(row * CLOUD_COLUMNS + column) * 3]);
        }
    }
    m_first_row = first;
    m_last_row = last;

    double left_width = 0;
    double right_width = 0;
    const double at_left = cloud_middle(left, &left_width);
    const double at_right = cloud_middle(right, &right_width);
    if (at_left < 0 || at_right < 0 || at_right - at_left < 0.10 || left_width > 0.25 || right_width > 0.25){
        forget();
        return false;
    }
    m_cloud_width = (left_width + right_width) / 2;

    //  The thin line below it says where the fruit falls: it need not be under
    //  the middle of the cloud.
    const auto line_of = [&](const Cells& now, double cloud){
        std::vector<size_t> below(CLOUD_COLUMNS, 0);
        size_t rows = 0;
        for (size_t row = last + 2; row < CLOUD_ROWS; row++){
            rows++;
            for (size_t column = 0; column < CLOUD_COLUMNS; column++){
                below[column] += apart(now.at(column, row), m_empty.at(column, row)) > CLEARLY / 2 ? 1 : 0;
            }
        }
        const size_t strongest = (size_t)(std::max_element(below.begin(), below.end()) - below.begin());
        if (rows < 6 || below[strongest] * 10 < rows * 3){
            return -1.0;
        }
        size_t begin = strongest;
        size_t end = strongest;
        while (begin > 0 && below[begin - 1] * 2 >= below[strongest]) begin--;
        while (end + 1 < CLOUD_COLUMNS && below[end + 1] * 2 >= below[strongest]) end++;
        const double x = column_x(((double)begin + (double)end) / 2);
        return end - begin <= CLOUD_COLUMNS / 40 && std::abs(x - cloud) < m_cloud_width ? x : -1.0;
    };
    const double line_left = line_of(left, at_left);
    const double line_right = line_of(right, at_right);
    if (line_left >= 0 && line_right >= 0 && std::abs((line_left - at_left) - (line_right - at_right)) < 0.01){
        m_offset = ((line_left - at_left) + (line_right - at_right)) / 2;
    }
    m_leftmost = at_left + m_offset;
    m_rightmost = at_right + m_offset;
    return true;
}

double CloudFinder::cloud_middle(const Cells& now, double* width) const{
    if (!m_empty.valid() || now.columns != CLOUD_COLUMNS || now.rows != CLOUD_ROWS){
        return -1;
    }
    //  Its upper part only: what hangs from it is another fruit each time.
    const size_t last = m_first_row + (m_last_row - m_first_row) * 6 / 10;
    std::vector<size_t> in_column(CLOUD_COLUMNS, 0);
    size_t most = 0;
    for (size_t column = 0; column < CLOUD_COLUMNS; column++){
        for (size_t row = m_first_row; row <= last; row++){
            in_column[column] += apart(now.at(column, row), m_empty.at(column, row)) > CLEARLY ? 1 : 0;
        }
        most = std::max(most, in_column[column]);
    }
    if (most * 3 < last - m_first_row + 1){
        return -1;
    }
    double sum = 0;
    double all = 0;
    size_t begin = CLOUD_COLUMNS;
    size_t end = 0;
    for (size_t column = 0; column < CLOUD_COLUMNS; column++){
        if (in_column[column] * 5 < most){
            continue;
        }
        sum += (double)in_column[column] * (double)column;
        all += (double)in_column[column];
        begin = std::min(begin, column);
        end = column;
    }
    const double wide = CLOUD_WIDTH * (double)(end - begin + 1) / (double)CLOUD_COLUMNS;
    if (width != nullptr){
        *width = wide;
    }
    //  Something else than the cloud: another screen.
    if (m_cloud_width > 0 && (wide < m_cloud_width / 2 || wide > m_cloud_width * 1.7)){
        return -1;
    }
    return column_x(sum / all);
}

double CloudFinder::find(const Cells& now) const{
    const double middle = cloud_middle(now);
    return middle < 0 ? middle : middle + m_offset;
}

CloudFinder::Hanging CloudFinder::hanging(const Cells& now) const{
    Hanging hanging;
    const double middle = find(now);
    if (middle < 0){
        return hanging;
    }
    //  What is there of strong colours (a cloud has none), from the middle
    //  outwards.
    const double at = (middle - CLOUD_X) / CLOUD_WIDTH * (double)CLOUD_COLUMNS - 0.5;
    const size_t reach = CLOUD_COLUMNS / 12;
    const size_t from = (size_t)std::max(at - (double)reach, 0.0);
    const size_t to = std::min((size_t)std::max(at + (double)reach, 0.0), CLOUD_COLUMNS - 1);
    std::vector<size_t> in_column(CLOUD_COLUMNS, 0);
    uint64_t sum[3] = {};
    size_t count = 0;
    for (size_t row = m_first_row; row <= std::min(m_last_row + 8, CLOUD_ROWS - 1); row++){
        for (size_t column = from; column <= to; column++){
            const uint8_t* cell = now.at(column, row);
            const int high = std::max({cell[0], cell[1], cell[2]});
            const int low = std::min({cell[0], cell[1], cell[2]});
            if (apart(cell, m_empty.at(column, row)) <= CLEARLY || high - low < 60){
                continue;
            }
            in_column[column]++;
            for (size_t channel = 0; channel < 3; channel++){
                sum[channel] += cell[channel];
            }
            count++;
        }
    }
    if (count < 20){
        return hanging;
    }
    //  As wide as it hangs together.
    const size_t most = *std::max_element(in_column.begin(), in_column.end());
    const size_t enough = std::max<size_t>(most / 6, 2);
    size_t begin = (size_t)std::clamp(at + 0.5, (double)from, (double)to);
    size_t end = begin;
    while (begin > from && in_column[begin - 1] >= enough) begin--;
    while (end < to && in_column[end + 1] >= enough) end++;
    for (size_t channel = 0; channel < 3; channel++){
        hanging.color[channel] = (uint8_t)(sum[channel] / count);
    }
    hanging.width = CLOUD_WIDTH * (double)(end - begin + 1) / (double)CLOUD_COLUMNS;
    return hanging;
}



//
//  The fruits.
//

namespace{

struct Kind{
    const char* name;
    double size;
    uint32_t color;
};
//  (Estimates: see the header. The sizes are parts of the width of the box.)
const Kind ALL_KINDS[KINDS] = {
    {"cherry",      0.07, 0xc81e2a},
    {"strawberry",  0.10, 0xee4a34},
    {"grape",       0.13, 0x9a50d2},
    {"dekopon",     0.15, 0xfab432},
    {"orange",      0.19, 0xf58220},
    {"apple",       0.23, 0xe1282c},
    {"pear",        0.25, 0xf0ec8c},
    {"peach",       0.32, 0xfcaaaa},
    {"pineapple",   0.34, 0xf8e030},
    {"melon",       0.42, 0xaade5a},
    {"watermelon",  0.50, 0x348a34},
};

//  A colour without how bright it is.
struct Tint{
    double hue;             //  0 to 360.
    double saturation;      //  0 to 1.
    double value;
};
Tint tint_of(const uint8_t color[3]){
    const double red = color[0];
    const double green = color[1];
    const double blue = color[2];
    const double high = std::max({red, green, blue});
    const double low = std::min({red, green, blue});
    const double range = high - low;
    Tint tint{0, high <= 0 ? 0 : range / high, high / 255};
    if (range > 0){
        tint.hue =
            high == red ? 60 * (green - blue) / range :
            high == green ? 60 * (blue - red) / range + 120 :
            60 * (red - green) / range + 240;
        tint.hue += tint.hue < 0 ? 360 : 0;
    }
    return tint;
}
void split_color(uint32_t color, uint8_t channels[3]){
    channels[0] = (uint8_t)(color >> 16);
    channels[1] = (uint8_t)(color >> 8);
    channels[2] = (uint8_t)color;
}

//  The fruits of about the same colour, which only their size tells apart.
enum Group : uint8_t{
    NOTHING,
    RED,
    ORANGE,
    PALE_YELLOW,
    YELLOW,
    PINK,
    LIGHT_GREEN,
    DARK_GREEN,
    PURPLE,
};
Group group_of(const uint8_t color[3]){
    const Tint tint = tint_of(color);
    if (tint.saturation < 0.2 || tint.value < 0.15){
        return NOTHING;
    }
    if (tint.hue >= 335 || tint.hue < 18){
        return tint.saturation < 0.55 && tint.value > 0.75 ? PINK : RED;
    }
    if (tint.hue < 44){
        return ORANGE;
    }
    if (tint.hue < 68){
        return tint.saturation < 0.6 ? PALE_YELLOW : YELLOW;
    }
    if (tint.hue < 175){
        return tint.value > 0.7 ? LIGHT_GREEN : DARK_GREEN;
    }
    return tint.hue >= 245 ? PURPLE : NOTHING;
}

}   //  namespace

const char* kind_name(int kind){
    return kind >= 1 && kind <= KINDS ? ALL_KINDS[kind - 1].name : "?";
}
double kind_size(int kind){
    return kind >= 1 && kind <= KINDS ? ALL_KINDS[kind - 1].size : 0;
}
uint32_t kind_color(int kind){
    return kind >= 1 && kind <= KINDS ? ALL_KINDS[kind - 1].color : 0;
}

int kind_of(const uint8_t color[3], double size){
    switch (group_of(color)){
    case RED:           return size < 0.085 ? 1 : size < 0.165 ? 2 : 6;
    case PURPLE:        return 3;
    case ORANGE:        return size < 0.17 ? 4 : 5;
    case PALE_YELLOW:   return 7;
    case PINK:          return 8;
    case YELLOW:        return 9;
    case LIGHT_GREEN:   return 10;
    case DARK_GREEN:    return 11;
    case NOTHING:       break;
    }
    return 0;
}

BoxView read_box(const ImageViewRGB32& picture, const Box& box){
    BoxView view;
    if (!picture || box.width() <= 0.02 || box.height() <= 0.02){
        return view;
    }
    const size_t COLUMNS = 100;
    //  (Square cells.)
    const double shape = box.height() * (double)picture.height() / (box.width() * (double)picture.width());
    const size_t rows = (size_t)std::clamp(shape * (double)COLUMNS + 0.5, 20.0, 300.0);
    const Cells cells = shrink(picture, box.left, box.top, box.width(), box.height(), COLUMNS, rows);

    //  The colour of the empty box: the one that most of its upper quarter has.
    //  (The pile seldom gets there.)
    uint8_t empty[3] = {};
    {
        std::vector<uint32_t> found(4096, 0);
        std::vector<uint64_t> sums(4096 * 3, 0);
        const auto slot_of = [](const uint8_t* cell){
            return ((size_t)(cell[0] >> 4) << 8) | ((size_t)(cell[1] >> 4) << 4) | (size_t)(cell[2] >> 4);
        };
        for (size_t row = 0; row < rows / 4; row++){
            for (size_t column = 0; column < COLUMNS; column++){
                const uint8_t* cell = cells.at(column, row);
                const size_t slot = slot_of(cell);
                found[slot]++;
                for (size_t channel = 0; channel < 3; channel++){
                    sums[slot * 3 + channel] += cell[channel];
                }
            }
        }
        const size_t slot = (size_t)(std::max_element(found.begin(), found.end()) - found.begin());
        for (size_t channel = 0; channel < 3; channel++){
            empty[channel] = (uint8_t)(sums[slot * 3 + channel] / std::max<uint32_t>(found[slot], 1));
        }
    }

    //  What each cell is, and then what most of its neighbours are: a face or a
    //  stripe on a fruit is not another one.
    std::vector<uint8_t> groups(COLUMNS * rows, NOTHING);
    std::vector<uint8_t> filled(COLUMNS * rows, 0);
    for (size_t row = 0; row < rows; row++){
        for (size_t column = 0; column < COLUMNS; column++){
            const uint8_t* cell = cells.at(column, row);
            const bool here = apart(cell, empty) > CLEARLY;
            filled[row * COLUMNS + column] = here ? 1 : 0;
            groups[row * COLUMNS + column] = here ? (uint8_t)group_of(cell) : (uint8_t)NOTHING;
        }
    }
    std::vector<uint8_t> smooth = groups;
    for (size_t row = 1; row + 1 < rows; row++){
        for (size_t column = 1; column + 1 < COLUMNS; column++){
            int votes[16] = {};
            for (size_t y = row - 1; y <= row + 1; y++){
                for (size_t x = column - 1; x <= column + 1; x++){
                    votes[groups[y * COLUMNS + x] & 15]++;
                }
            }
            const int* best = std::max_element(votes, votes + 16);
            if (*best >= 5){
                smooth[row * COLUMNS + column] = (uint8_t)(best - votes);
            }
        }
    }

    //  Two of one kind do not lie next to each other: they would be one of the
    //  next. So what hangs together in one colour is one fruit.
    std::vector<uint8_t> taken(COLUMNS * rows, 0);
    std::vector<size_t> open;
    for (size_t start = 0; start < smooth.size(); start++){
        if (taken[start] || smooth[start] == NOTHING){
            continue;
        }
        const uint8_t group = smooth[start];
        open.assign(1, start);
        taken[start] = 1;
        size_t area = 0;
        size_t left = COLUMNS;
        size_t right = 0;
        size_t top = rows;
        size_t bottom = 0;
        uint64_t sum[3] = {};
        while (!open.empty()){
            const size_t at = open.back();
            open.pop_back();
            const size_t column = at % COLUMNS;
            const size_t row = at / COLUMNS;
            area++;
            left = std::min(left, column);
            right = std::max(right, column);
            top = std::min(top, row);
            bottom = std::max(bottom, row);
            for (size_t channel = 0; channel < 3; channel++){
                sum[channel] += cells.at(column, row)[channel];
            }
            const auto go = [&](size_t next){
                if (!taken[next] && smooth[next] == group){
                    taken[next] = 1;
                    open.push_back(next);
                }
            };
            if (column > 0) go(at - 1);
            if (column + 1 < COLUMNS) go(at + 1);
            if (row > 0) go(at - COLUMNS);
            if (row + 1 < rows) go(at + COLUMNS);
        }
        const double wide = (double)(right - left + 1);
        const double high = (double)(bottom - top + 1);
        //  A round thing: about as wide as high, and it fills that.
        if (area < 14 || wide > high * 1.7 || high > wide * 1.7 || (double)area < wide * high * 0.45){
            continue;
        }
        Fruit fruit;
        uint8_t color[3];
        for (size_t channel = 0; channel < 3; channel++){
            color[channel] = (uint8_t)(sum[channel] / area);
        }
        fruit.size = std::max(wide, high) / (double)COLUMNS;
        fruit.kind = kind_of(color, fruit.size);
        fruit.x = ((double)left + wide / 2) / (double)COLUMNS * 100;
        fruit.y = 100 - ((double)top + high / 2) / (double)rows * 100;
        if (fruit.kind != 0){
            view.fruits.push_back(fruit);
        }
    }
    std::stable_sort(view.fruits.begin(), view.fruits.end(), [](const Fruit& first, const Fruit& second){
        return first.size > second.size;
    });

    //  The pile: in each tenth the highest place where a good part of it is
    //  filled. (The line from the cloud is thinner.)
    for (size_t part = 0; part < 10; part++){
        for (size_t row = 0; row + 1 < rows; row++){
            size_t here = 0;
            for (size_t column = part * COLUMNS / 10; column < (part + 1) * COLUMNS / 10; column++){
                here += filled[row * COLUMNS + column] && filled[(row + 1) * COLUMNS + column] ? 1 : 0;
            }
            if (here >= 4){
                view.heights[part] = 100 - (double)row / (double)rows * 100;
                break;
            }
        }
        view.highest = std::max(view.highest, view.heights[part]);
    }
    return view;
}



}
}
}
}

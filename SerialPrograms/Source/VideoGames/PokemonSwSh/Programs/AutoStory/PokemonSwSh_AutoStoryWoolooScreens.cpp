/*  PokemonSwSh AutoStory: what a pen of Turffield's Gym looks like
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryScreens.h"
#include "PokemonSwSh_AutoStoryWoolooScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{


//  The top strip shows what is beyond the mat: the bales from far away, the
//  bales of the next pen, fences and the top of the board.
constexpr int TOP_STRIP = 54;
const Box STRIP{0, 0, FRAME_WIDTH, TOP_STRIP};
const Box BELOW_STRIP{0, TOP_STRIP, FRAME_WIDTH, FRAME_HEIGHT - TOP_STRIP};

//  A box this near to the edge of the frame touches it.
constexpr double EDGE = 1;

constexpr uint32_t MARKED = 0xffffffff;
constexpr uint32_t UNMARKED = 0xff000000;

//  The pixels that pass the test. Capture cards differ more in how light and how
//  strong a color is than in which of its channels is the highest, so the tests
//  compare the channels.
template <typename Test>
ImageRGB32 mark(const ImageViewRGB32& frame, Test test){
    ImageRGB32 ret(frame.width(), frame.height());
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            ret.pixel(x, y) = test(Color(frame.pixel(x, y))) ? MARKED : UNMARKED;
        }
    }
    return ret;
}

//  The limits are for 1920 x 1080. A smaller frame only has whole pixels of its
//  own, and the limit is rounded down to one of those.
std::vector<Blob> find_marked(const ImageViewRGB32& marks, const Box& box, double min_area){
    const double scale_x = (double)FRAME_WIDTH / (double)marks.width();
    const double scale_y = (double)FRAME_HEIGHT / (double)marks.height();
    const double pixels = std::floor(min_area / (scale_x * scale_y));
    return find_blobs(marks, box, MARKED, MARKED, pixels * scale_x * scale_y);
}


//
//  White: the Wooloo, the player's shirt, the pictures on the mat, the bucket
//

//  Wool is 213/189/195 at its darkest 5%, and 239/224/229 in the middle. Grass,
//  paths, wood and hay all have a channel far below 170.
constexpr int WHITE_LIMIT = 170;
//  A dark capture card makes the wool as dark as 150. Then the lightest white of
//  the frame is darker too: 205 to 225, where it is 220 to 255 with the others.
constexpr int DARKEST_WHITE_LIMIT = 150;
constexpr double LIGHTEST_SHARE = 0.05;
constexpr int USUAL_LIGHTEST = 228;
constexpr double LIMIT_PER_LIGHTEST = 0.75;
//  The shade of wool is more red than blue or green.
constexpr int MORE_RED = 10;
//  A far Wooloo half behind another one is about 650 pixels.
constexpr double MIN_WHITE_AREA = 250;

//  The pictures and lines on the mat are thin: little of their box is white.
constexpr double MIN_FILL = 0.35;
//  From this size it is a flock, with gaps between its Wooloo.
constexpr double FLOCK_AREA = 12000;
constexpr double MIN_FLOCK_FILL = 0.25;

//  Of the width of one Wooloo there. The bucket at the entrance is smaller.
constexpr double MIN_WIDTH = 0.65;
constexpr double MIN_WIDTH_BY_PLAYER = 0.85;
constexpr double MIN_HEIGHT = 0.45;

//  The player's shirt and legs are here wherever the camera is.
constexpr double PLAYER_FIRST_ROW = 530;
constexpr double PLAYER_LAST_ROW = 640;
//  The row of a player who is not found.
constexpr double USUAL_PLAYER_ROW = 575;

int lowest_channel(const Color& pixel){
    return std::min({(int)pixel.red(), (int)pixel.green(), (int)pixel.blue()});
}

//  From where the lowest channel is white in this frame.
int find_white_limit(const ImageViewRGB32& frame){
    std::array<size_t, 256> pixels{};
    size_t all = 0;
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            const int lowest = lowest_channel(Color(frame.pixel(x, y)));
            if (lowest >= DARKEST_WHITE_LIMIT){
                pixels[lowest]++;
                all++;
            }
        }
    }
    int lightest = 255;
    size_t lighter = pixels[lightest];
    while (lightest > DARKEST_WHITE_LIMIT && (double)lighter < LIGHTEST_SHARE * (double)all){
        lightest--;
        lighter += pixels[lightest];
    }
    const long limit = WHITE_LIMIT - std::lround(LIMIT_PER_LIGHTEST * (USUAL_LIGHTEST - lightest));
    return (int)std::clamp<long>(limit, DARKEST_WHITE_LIMIT, WHITE_LIMIT);
}
ImageRGB32 mark_white(const ImageViewRGB32& frame){
    const int limit = find_white_limit(frame);
    return mark(frame, [limit](const Color& pixel){
        return lowest_channel(pixel) >= limit && (int)pixel.red() >= limit + MORE_RED;
    });
}

enum class White{
    WOOL,
    PLAYER,
    OTHER,
};

//  One Wooloo is about 37 pixels wide in row 100 and 60 in row 330.
double wooloo_width(double row){
    return 27 + 0.1 * row;
}
bool level_with_player(double row){
    return between(row, PLAYER_FIRST_ROW, PLAYER_LAST_ROW);
}
bool cut_at_side(const Blob& blob){
    return blob.x <= EDGE || blob.x + blob.w >= FRAME_WIDTH - EDGE;
}
bool cut_at_bottom(const Blob& blob){
    return blob.y + blob.h >= FRAME_HEIGHT - EDGE;
}

White what_is(const Blob& blob){
    if (blob.fill() < (blob.area >= FLOCK_AREA ? MIN_FLOCK_FILL : MIN_FILL)){
        return White::OTHER;
    }
    const double row = blob.center_y();
    const bool by_player = level_with_player(row);
    const double expected = wooloo_width(row);
    //  A cut one is less wide than it is.
    const double across = cut_at_side(blob) ? blob.h : blob.w;
    if (across >= (by_player ? MIN_WIDTH_BY_PLAYER : MIN_WIDTH) * expected &&
        (cut_at_bottom(blob) || blob.h >= MIN_HEIGHT * expected)
    ){
        return White::WOOL;
    }
    //  Smaller than a Wooloo would be that near.
    return by_player ? White::PLAYER : White::OTHER;
}

StoryWool wool_of(const Blob& blob){
    const bool side = cut_at_side(blob);
    const bool bottom = cut_at_bottom(blob);
    return {
        .x = blob.center_x(),
        .y = blob.center_y(),
        .area = blob.area,
        .radius = std::max(blob.w, blob.h) / 2,
        .cut = side || bottom,
        .cut_below = bottom && !side,
    };
}

//  The one nearest to the middle column: the camera keeps the player there
//  unless a wall stops it. The first one of two that are as near.
std::optional<StoryPoint> find_player(const std::vector<Blob>& whites){
    constexpr double MIDDLE = FRAME_WIDTH / 2;
    std::optional<StoryPoint> ret;
    for (const Blob& blob : whites){
        if (what_is(blob) == White::PLAYER &&
            (!ret || std::abs(blob.center_x() - MIDDLE) < std::abs(ret->x - MIDDLE))
        ){
            ret = StoryPoint{blob.center_x(), blob.center_y()};
        }
    }
    return ret;
}


//
//  Blue: the mats
//

//  A mat is 75/107/190 in the middle. In its shade, with the darkest capture
//  card, its blue is 118.
bool is_mat(const Color& pixel){
    const int red = pixel.red();
    const int green = pixel.green();
    const int blue = pixel.blue();
    return blue >= 110 && green >= 45 && blue - red >= 45 && blue - green >= 20;
}
//  A far mat is about 9000 pixels. One that shows 2500 is mostly behind Wooloo
//  that have not reached it.
constexpr double MIN_MAT_AREA = 3500;
//  With its top edge this far down the frame, the bales behind it are below the
//  top strip.
constexpr double NEAR_MAT_TOP = 250;

bool is_inside(const Blob& inner, const Blob& outer){
    return inner.x >= outer.x &&
        inner.y >= outer.y &&
        inner.x + inner.w <= outer.x + outer.w &&
        inner.y + inner.h <= outer.y + outer.h;
}

//  Without the blue inside the white pictures of a mat, which would be mats of
//  their own.
std::vector<Blob> find_mats(const ImageViewRGB32& frame){
    const std::vector<Blob> blues = find_marked(mark(frame, is_mat), BELOW_STRIP, MIN_MAT_AREA);
    std::vector<Blob> ret;
    for (const Blob& blue : blues){
        const bool inner = std::any_of(blues.begin(), blues.end(), [&](const Blob& other){
            return &other != &blue && is_inside(blue, other);
        });
        if (!inner){
            ret.emplace_back(blue);
        }
    }
    return ret;
}


//
//  Orange: the bales
//

//  Bales are 185/122/24 in the middle, and dirt is 212/170/80. The two are apart
//  where red is 1.26 of green and 1.05 of blue: that line fits 13 capture cards
//  best. Dirt in bright sun has too much green for it with some of them.
bool is_bale(const Color& pixel){
    const int red = pixel.red();
    const int green = pixel.green();
    const int blue = pixel.blue();
    return red >= 115 && green <= 145 && blue <= 80 &&
        5 * green >= 2 * red &&
        100 * red + 4200 > 126 * green + 105 * blue;
}
//  Without the dirt near the player.
const Box BALES_BOX{0, TOP_STRIP, FRAME_WIDTH, 760 - TOP_STRIP};
//  Far ones are about 10000 pixels, and an orange digit of the board a few
//  hundred.
constexpr double MIN_BALES_AREA = 8000;
//  Those of this pen are 4500 to 14000 pixels in the strip, and those of the
//  next one, behind this pen's mat once its bales have fallen, a few hundred.
constexpr double MIN_BALES_AREA_STRIP = 4000;

//  The scene in which they fall has no player and shows them from nearby. The
//  player may also be hidden by a Wooloo while the bales stand, so the bales have
//  to look near too. Behind a mat, from where the player's camera is, they are as
//  wide and as high as the row says in which they stand: 0.92 to 1.07 of this. In
//  most of the scene they are 1.28 to 1.52 of it. Seen from low they are 0.96 to
//  1.16, too little to tell: there the board counts 20 of 20, which ends the pen.
constexpr double MIN_FALLING_AREA = 75000;
constexpr double NEARER_THAN_STANDING = 1.2;
double standing_width(double bottom){
    return 140 + 1.46 * bottom;
}
double standing_height(double bottom){
    return 50 + 0.46 * bottom;
}
bool look_near(const Blob& bales){
    const double bottom = bales.y + bales.h;
    return bales.area >= MIN_FALLING_AREA && (
        bales.w >= NEARER_THAN_STANDING * standing_width(bottom) ||
        bales.h >= NEARER_THAN_STANDING * standing_height(bottom)
    );
}


}   //  namespace


StoryPenLook read_story_pen(const ImageViewRGB32& frame){
    StoryPenLook ret;
    if (!frame){
        return ret;
    }
    ret.on_field = !story_left_overworld(frame);

    std::vector<Blob> whites = find_marked(mark_white(frame), BELOW_STRIP, MIN_WHITE_AREA);
    std::stable_sort(whites.begin(), whites.end(), [](const Blob& a, const Blob& b){
        return a.center_y() < b.center_y();
    });
    ret.player = find_player(whites);
    const double player_y = ret.player ? ret.player->y : USUAL_PLAYER_ROW;

    //  The mat where the Wooloo go is north of the player. South of them is the
    //  one of the last pen, and that is also the one that they stand on when a
    //  pen starts.
    std::vector<double> mats_north;
    for (const Blob& mat : find_mats(frame)){
        const double bottom = mat.y + mat.h;
        if (bottom < player_y){
            mats_north.emplace_back(bottom);
        }
        ret.mat_behind = ret.mat_behind || mat.y > player_y;
        ret.mat_near = ret.mat_near || (mat.y >= NEAR_MAT_TOP && mat.y < player_y);
    }

    //  Those that have landed make one blob with the pictures of the mat, and the
    //  board beside it looks like wool too.
    for (const Blob& blob : whites){
        if (what_is(blob) != White::WOOL){
            continue;
        }
        const bool at_mat = std::any_of(mats_north.begin(), mats_north.end(), [&](double bottom){
            return blob.center_y() <= bottom;
        });
        if (at_mat){
            ret.landed++;
        }else{
            ret.wool.emplace_back(wool_of(blob));
        }
    }

    const ImageRGB32 bale_marks = mark(frame, is_bale);
    const std::vector<Blob> bales = find_marked(bale_marks, BALES_BOX, MIN_BALES_AREA);
    ret.bales = !bales.empty();
    ret.bales_far = !find_marked(bale_marks, STRIP, MIN_BALES_AREA_STRIP).empty();
    ret.falling = !ret.player && std::any_of(bales.begin(), bales.end(), look_near);
    return ret;
}



}
}
}

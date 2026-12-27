/*  AIPlaysAll AI Plays: what the program does for the AI in Suika Game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tool "drop_at": the cloud goes to a place over the box, checked with
 *  the picture after each push, the fruit falls, and once all lies still the AI
 *  gets a picture of the box and what the program makes out in it. (How the
 *  cloud is found: ClaudePlays_Suika.h. No real picture of the game was at hand
 *  for any of this.)
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_ScreenExperts.h"
#include "ClaudePlays_Suika.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

using namespace Suika;
using std::chrono::milliseconds;

//  After a push the picture has to come through the capture card.
const milliseconds LOOK_AFTER(100);
//  The shortest push that a game sees for certain: more than a frame.
const int SHORTEST_PUSH = 24;
//  How far beside the place is good enough, as a part of the box's width.
const double GOOD_ENOUGH = 0.012;
//  How long the cloud needs from wall to wall until that is measured.
const double TRAVEL_MS = 1300;

std::string whole(double number){
    return std::to_string((int)std::floor(number + 0.5));
}

PlayResult refused(std::string why){
    PlayResult result;
    result.is_error = true;
    result.text = std::move(why);
    return result;
}


class SuikaExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Suika Game (drops at a place, seen on the screen)";
    }
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override{
        return "";
    }
    virtual void player_played() override{
        m_cloud.forget();
    }
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;

private:
    Cells look(PlayConsole& console) const{
        Cells cells;
        console.wait(LOOK_AFTER);
        console.screen([&](const ImageViewRGB32& picture){
            cells = CloudFinder::look(picture);
        });
        return cells;
    }
    Cells look_at_box(PlayConsole& console) const{
        Cells cells;
        console.screen([&](const ImageViewRGB32& picture){
            cells = shrink(picture, m_box.left, m_box.top, m_box.width(), m_box.height(), 60, 80);
        });
        return cells;
    }
    void push(PlayConsole& console, bool right, double duration) const{
        PadInput input;
        if (m_stick){
            input.stick_x = right ? 1 : -1;
        }else{
            input.buttons.push_back(right ? "RIGHT" : "LEFT");
        }
        console.hold(input, milliseconds((int)std::clamp(duration, (double)SHORTEST_PUSH, 4000.0)));
    }
    Cells to_wall(PlayConsole& console, bool right) const;
    bool learn(PlayConsole& console);
    bool find_cloud(PlayConsole& console);
    //  The walls of the box where the middle of a fruit counts, as fractions of
    //  the picture.
    double left_wall() const;
    double right_wall() const;
    //  Brings the cloud over "target" (a fraction of the picture's width); where
    //  it came to, below 0: lost out of sight.
    double move_to(PlayConsole& console, double target);
    int hanging_kind(const Cells& cells) const;

    CloudFinder m_cloud;
    Box m_box;
    bool m_box_given = false;
    //  The d-pad did nothing, so the stick moves the cloud.
    bool m_stick = false;
    //  Of the cloud, in widths of the picture for each millisecond; 0: not
    //  measured yet.
    double m_speed = 0;
    double m_travel_ms = TRAVEL_MS;
    //  Half of the fruit that hung there when the walls were found, as a part of
    //  the picture's width.
    double m_half_fruit = 0.015;
};


std::string SuikaExpert::instructions() const{
    return
        "Use drop_at for every fruit: it brings the cloud to a place over the box, lets the fruit go, waits until all lies "
        "still and gives you a picture of the box with the next fruits. x is 0 at the left wall and 100 at the right wall. "
        "One drop at a time, and look at the picture before the next one: a fruit seldom stays where it fell.\n"
        "The kinds, from small to large: cherry, strawberry, grape, dekopon, orange, apple, pear, peach, pineapple, melon, "
        "watermelon. Two of a kind that touch become one of the next kind, in the place between them. Only the first five "
        "hang from the cloud. The more kinds you climb, the more points: a pair of large ones is worth many small ones.\n"
        "How good players play: keep the largest fruit in one lower corner, the next one beside it, and so on along the floor "
        "in the order of their size, so that a merge touches its next partner by itself. Drop small ones on the side of the "
        "small ones. Never leave a small fruit under or between large ones: it blocks the merge for the rest of the game, so "
        "drop it next to its own kind first, even when that gives nothing now. Look at the next fruit: put this one where the next can "
        "merge with it. Aim at the side of a fruit to make the falling one roll down that side; a fruit that fits nowhere goes "
        "on the lowest place at the small end. Merges push their neighbours up and aside, so with little room left do the ones "
        "low in the pile first. The game is over when fruits stay above the line at the top of the box: from three quarters of the height on, "
        "bring the pile down before you wait for a large merge.\n"
        "There is no hurry and no need to save: the game ends by itself and shows the points. After that A or the button on the "
        "screen begins again. For menus and the end of a game use press and look, not drop_at.";
}

std::vector<PlayTool> SuikaExpert::tools() const{
    return {PlayTool{
        "drop_at",
        "Drops the fruit that hangs from the cloud: moves the cloud over x, checks that on the screen, presses A and waits "
        "until the fruits lie still. The first call takes a few seconds more, as the cloud goes to both walls to learn where "
        "they are. The answer says where it fell, what hangs next and, as a hint by colour and size, what lies in the box, "
        "with a picture. Nothing is dropped when the cloud cannot be seen.",
        R"json({
"type": "object",
"properties": {
"x": {"type": "number", "minimum": 0, "maximum": 100, "description": "Where the middle of the fruit goes: 0 is against the left wall, 50 the middle, 100 against the right wall."},
"picture": {"type": "boolean", "description": "Whether a picture of the box comes with the answer. True when left out."},
"box": {"type": "object", "properties": {"left": {"type": "number"}, "right": {"type": "number"}, "top": {"type": "number"}, "bottom": {"type": "number"}}, "description": "Only when the answers are off: where the inside of the box is on the whole screen, in percent of its width and height (top: the line at the top). It is kept from then on."},
"blind": {"type": "boolean", "description": "Only when the program says that it does not see the cloud although it is there: moves by time instead."},
"travel_ms": {"type": "integer", "description": "For blind: how long the cloud needs from wall to wall, when drops fall short (give more) or too far (give less)."}
},
"required": ["x"],
"additionalProperties": false
})json",
        false
    }};
}


Cells SuikaExpert::to_wall(PlayConsole& console, bool right) const{
    push(console, right, 1500);
    Cells before = look(console);
    for (int again = 0; again < 4 && before.valid(); again++){
        push(console, right, 600);
        Cells now = look(console);
        const bool stays = cells_changed(before, now) < 0.004;
        before = std::move(now);
        if (stays){
            break;
        }
    }
    return before;
}

bool SuikaExpert::learn(PlayConsole& console){
    m_speed = 0;
    for (int attempt = 0; attempt < 2; attempt++){
        const Cells left = to_wall(console, false);
        const Cells right = to_wall(console, true);
        if (m_cloud.learn(left, right)){
            const double width = std::max(m_cloud.hanging(left).width, m_cloud.hanging(right).width);
            const double way = m_cloud.rightmost() - m_cloud.leftmost();
            m_half_fruit = std::clamp(width > 0 ? width / 2 : way * 0.05, way * 0.02, way * 0.14);
            break;
        }
        if (attempt == 0 && !console.layout().sticks.empty()){
            m_stick = !m_stick;
        }else{
            m_stick = false;
            return false;
        }
    }
    if (!m_cloud.learned()){
        return false;
    }
    const int TIME = 250;
    push(console, false, TIME);
    const double at = m_cloud.find(look(console));
    const double way = at < 0 ? 0 : m_cloud.rightmost() - at;
    const double all = m_cloud.rightmost() - m_cloud.leftmost();
    //  (It cannot be faster than wall to wall in the time of the push.)
    m_speed = way > all / 100 ? way / TIME : all / TRAVEL_MS;
    m_travel_ms = all / m_speed;
    return true;
}

bool SuikaExpert::find_cloud(PlayConsole& console){
    if (m_cloud.learned()){
        //  (The next fruit comes a moment after the last one.)
        for (int again = 0; again < 3; again++){
            if (m_cloud.find(look(console)) >= 0){
                return true;
            }
            console.wait(milliseconds(300));
        }
        m_cloud.forget();
    }
    return learn(console);
}

double SuikaExpert::left_wall() const{
    //  The fruit stops when it touches the wall, half a fruit before it. The box
    //  as given counts when it fits to that.
    const double gap = m_cloud.leftmost() - m_box.left;
    return m_box_given && gap >= 0 && gap <= m_half_fruit * 3 ? m_box.left : m_cloud.leftmost() - m_half_fruit;
}
double SuikaExpert::right_wall() const{
    const double gap = m_box.right - m_cloud.rightmost();
    return m_box_given && gap >= 0 && gap <= m_half_fruit * 3 ? m_box.right : m_cloud.rightmost() + m_half_fruit;
}

double SuikaExpert::move_to(PlayConsole& console, double target){
    const double all = m_cloud.rightmost() - m_cloud.leftmost();
    target = std::clamp(target, m_cloud.leftmost(), m_cloud.rightmost());
    double at = m_cloud.find(look(console));
    double nearest = at;
    for (int turn = 0; turn < 12 && at >= 0; turn++){
        const double way = target - at;
        if (std::abs(way) <= all * GOOD_ENOUGH){
            return at;
        }
        const double duration = std::max(std::abs(way) / m_speed, (double)SHORTEST_PUSH);
        push(console, way > 0, duration);
        const double now = m_cloud.find(look(console));
        if (now < 0){
            return now;
        }
        const double moved = std::abs(now - at);
        //  It stands against the wall (a large fruit stops earlier).
        if (moved < all * 0.002 && std::abs(way) < all * 0.12 && duration >= 2 * SHORTEST_PUSH){
            return now;
        }
        //  A long push measures the speed anew.
        if (moved > all * 0.15 && now > m_cloud.leftmost() + all * 0.02 && now < m_cloud.rightmost() - all * 0.02){
            m_speed = std::clamp(moved / duration, m_speed / 2, m_speed * 2);
            m_travel_ms = all / m_speed;
        }
        //  The shortest push goes further than the way that is left: this is as
        //  near as it gets.
        if (duration <= SHORTEST_PUSH && std::abs(target - now) >= std::abs(way) && turn >= 2){
            if (std::abs(target - now) <= std::abs(target - nearest) * 1.5){
                return now;
            }
        }
        at = now;
        if (std::abs(target - at) < std::abs(target - nearest)){
            nearest = at;
        }
    }
    return at;
}

int SuikaExpert::hanging_kind(const Cells& cells) const{
    const CloudFinder::Hanging hanging = m_cloud.hanging(cells);
    if (hanging.width <= 0){
        return 0;
    }
    const int kind = kind_of(hanging.color, hanging.width / std::max(right_wall() - left_wall(), 0.01));
    //  (Only the first five come from the cloud.)
    return kind == 6 ? 2 : kind <= 5 ? kind : 0;
}


PlayResult SuikaExpert::run(const PlayCall& call, PlayConsole& console){
    if (call.name != "drop_at"){
        return refused("There is no tool \"" + call.name + "\" for Suika Game.");
    }
    const QJsonObject input =
        QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
    bool is_number = input.value("x").isDouble();
    double x = input.value("x").toDouble();
    if (!is_number){
        x = input.value("x").toString().remove('%').toDouble(&is_number);
    }
    if (!is_number || x < 0 || x > 100){
        return refused("\"x\" has to be a number from 0 (the left wall) to 100 (the right wall). Nothing was dropped.");
    }
    const QJsonObject given = input.value("box").toObject();
    if (!given.isEmpty()){
        Box box = m_box;
        const auto take = [&](const char* name, double& value){
            if (given.value(QLatin1String(name)).isDouble()){
                value = given.value(QLatin1String(name)).toDouble() / 100;
            }
        };
        take("left", box.left);
        take("right", box.right);
        take("top", box.top);
        take("bottom", box.bottom);
        if (box.left < 0 || box.top < 0 || box.right > 1 || box.bottom > 1 || box.width() < 0.1 || box.height() < 0.2){
            return refused("That is no box: left, right, top and bottom are percent of the whole screen, from its upper left corner. Nothing was dropped.");
        }
        m_box = box;
        m_box_given = true;
    }
    const bool blind = input.value("blind").toBool();
    if (input.value("travel_ms").isDouble()){
        m_travel_ms = std::clamp(input.value("travel_ms").toDouble(), 200.0, 8000.0);
    }

    PlayResult result;
    std::string& text = result.text;
    int fruit = 0;
    if (blind){
        push(console, false, m_travel_ms * 1.4 + 200);
        push(console, true, m_travel_ms * x / 100);
        text = "Dropped at about x " + whole(x) + ", by time (" + whole(m_travel_ms) + " ms from wall to wall), not seen.";
    }else{
        if (!find_cloud(console)){
            return refused(
                "Nothing was dropped: LEFT and RIGHT move no cloud over the box that the program can see. Look at the screen. If a menu "
                "or the end of the game is there, use press. If the cloud is there with a fruit, call drop_at with \"blind\": true."
            );
        }
        if (!m_box_given){
            //  What was seen of the walls is better than what was assumed.
            m_box.left = left_wall();
            m_box.right = right_wall();
        }
        const double left = left_wall();
        const double width = right_wall() - left;
        const double at = move_to(console, left + width * x / 100);
        if (at < 0){
            m_cloud.forget();
            return refused("Nothing was dropped: the cloud went out of sight on its way. Look at the screen.");
        }
        fruit = hanging_kind(look(console));
        text = "Dropped" + (fruit == 0 ? std::string() : std::string(" (it looked like a ") + kind_name(fruit) + ")") +
            " at x " + whole((at - left) / width * 100) + ".";
        const double beside = std::abs((at - left) / width * 100 - x);
        if (beside > 3){
            text += x < 12 || x > 88
                ? " That is against the wall: it goes no further."
                : " The cloud did not come nearer to x " + whole(x) + ".";
        }
    }

    //  Down it goes, until two looks in a row are the same.
    const Cells before = look_at_box(console);
    PadInput press;
    press.buttons.push_back("A");
    console.hold(press, milliseconds(100));
    console.wait(milliseconds(500));
    Cells last = look_at_box(console);
    double most_changed = cells_changed(before, last);
    int still = 0;
    for (int looks = 0; looks < 24 && still < 2; looks++){
        console.wait(milliseconds(250));
        Cells now = look_at_box(console);
        still = cells_changed(last, now) < 0.004 ? still + 1 : 0;
        most_changed = std::max(most_changed, cells_changed(before, now));
        last = std::move(now);
    }
    if (!last.valid()){
        text += " There is no picture from the console now.";
        return result;
    }
    if (still < 2){
        text += " Something in the box still moves.";
    }
    if (most_changed < 0.002){
        text += " Nothing changed in the box, though: look at the screen whether it fell.";
    }

    //  What there is to see now.
    const bool wants_picture = !input.value("picture").isBool() || input.value("picture").toBool();
    BoxView view;
    Cells cells;
    console.screen([&](const ImageViewRGB32& picture){
        cells = CloudFinder::look(picture);
        view = read_box(picture, m_box);
        if (wants_picture){
            //  The box, with the cloud over it and the next fruit at its right.
            const double from = std::max(m_box.left - 0.05, 0.0);
            const double to = std::min(m_box.right + 0.25, 1.0);
            const size_t first = (size_t)(from * (double)picture.width());
            const size_t wide = std::min((size_t)((to - from) * (double)picture.width()), picture.width() - first);
            const int high = (int)std::min<size_t>(picture.height(), 480);
            result.image = Assistant::play_picture(
                picture.sub_image(first, 0, wide, picture.height()),
                (int)((double)wide * high / (double)picture.height()), high, 1, Assistant::PlayPictureFormat::JPEG
            );
        }
    });
    if (!blind){
        bool cloud = m_cloud.find(cells) >= 0;
        for (int again = 0; again < 3 && !cloud; again++){
            console.wait(milliseconds(300));
            cells = look(console);
            cloud = m_cloud.find(cells) >= 0;
        }
        const int next = cloud ? hanging_kind(cells) : 0;
        if (!cloud){
            text += " The cloud is not to be seen now: the game may be over. Look at the screen before you go on.";
        }else if (next != 0){
            text += std::string(" Now hangs: ") + kind_name(next) + " (by its colour and size).";
        }
    }
    const auto part = [&](size_t first, size_t second){
        return whole(*std::max_element(view.heights + first, view.heights + second));
    };
    text += "\nThe pile comes up to " + part(0, 3) + "% of the box at the left, " + part(3, 7) + "% in the middle and " + part(7, 10) + "% at the right.";
    if (view.highest >= 95){
        text += " THAT IS AT THE LINE: merge at the top now, or the game ends.";
    }else if (view.highest >= 80){
        text += " That is close to the line.";
    }
    if (!view.fruits.empty()){
        text += "\nMade out by colour and size, a hint that can be wrong (x and height in percent of the box, from its lower left corner): ";
        const size_t count = std::min<size_t>(view.fruits.size(), 16);
        for (size_t index = 0; index < count; index++){
            const Fruit& seen = view.fruits[index];
            text += (index == 0 ? "" : ", ") + std::string(kind_name(seen.kind)) + " " + whole(seen.x) + "/" + whole(seen.y);
        }
        text += view.fruits.size() > count ? " and " + std::to_string(view.fruits.size() - count) + " smaller ones." : ".";
    }
    if (!result.image.empty()){
        text += " [A picture of the box, the cloud and the next fruit.]";
    }
    return result;
}

}   //  namespace


std::unique_ptr<GameExpert> make_suika_expert(){
    return std::make_unique<SuikaExpert>();
}



}
}
}

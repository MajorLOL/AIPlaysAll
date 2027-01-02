/*  LGPE Story Generator: walks measured on pictures of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <utility>
#include "Measure.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{


std::vector<MeasuredWalk> read_walks(const std::string& path){
    std::ifstream in(path, std::ios::binary);
    if (!in){
        throw std::runtime_error("Unable to read: " + path);
    }
    std::vector<MeasuredWalk> ret;
    std::string line;
    while (std::getline(in, line)){
        if (!line.empty() && line.back() == '\r'){
            line.pop_back();
        }
        if (line.empty() || line[0] == '/'){
            continue;
        }
        if (line.rfind("walk ", 0) == 0){
            ret.push_back({line.substr(5), {}});
            continue;
        }
        std::istringstream fields(line);
        Place place;
        if (ret.empty() || !(fields >> place.x >> place.y >> place.view)
            || place.view.size() != GroundView::TEXT_LENGTH
        ){
            throw std::runtime_error("Not a place: " + line.substr(0, 40));
        }
        std::string more;
        if (fields >> more){
            if (more != "slide"){
                throw std::runtime_error("Not a place: " + line);
            }
            place.slide = true;
        }
        ret.back().places.push_back(place);
    }
    return ret;
}
void write_walks(const std::string& path, const std::vector<MeasuredWalk>& walks){
    std::ofstream out(path, std::ios::binary);
    out << "//  The walks of the Let's Go AutoStory, written by \"lgpe_storygen measure\": the\r\n"
           "//  places along each (hundredths of a tile to the right and up, seen from its\r\n"
           "//  first), and the brightness of the ground around them (GroundView). No picture\r\n"
           "//  of the game. \"slide\": from there to the next place the floor moves the player.\r\n"
           "//  How they were made: ../README.md.\r\n";
    for (const MeasuredWalk& walk : walks){
        out << "\r\nwalk " << walk.name << "\r\n";
        for (const Place& place : walk.places){
            out << place.x << " " << place.y << " " << place.view << (place.slide ? " slide" : "") << "\r\n";
        }
    }
    if (!out){
        throw std::runtime_error("Unable to write: " + path);
    }
}


Frames::Frames(const std::string& folder){
    std::ifstream in(folder + "/frames.bin", std::ios::binary);
    std::ifstream times(folder + "/times.txt");
    if (!in || !times){
        throw std::runtime_error("Unable to read frames.bin and times.txt in " + folder);
    }
    m_data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    for (double second = 0; times >> second;){
        m_times.push_back(second);
    }
    if (m_data.size() != m_times.size() * FRAME){
        throw std::runtime_error("frames.bin and times.txt do not have as many pictures.");
    }
}
const GroundView& Frames::view(size_t index){
    auto iter = m_views.find(index);
    if (iter == m_views.end()){
        if (index >= size()){
            throw std::runtime_error("No picture " + std::to_string(index));
        }
        GroundPicture picture;
        for (size_t i = 0; i < FRAME; i++){
            picture.brightness[i] = (float)(uint8_t)m_data[index * FRAME + i];
        }
        iter = m_views.emplace(index, GroundView(picture)).first;
    }
    return iter->second;
}


namespace{

//  A place about every 0.8 tile: the views of two in a row then have most of
//  the ground in common.
constexpr double APART = 0.8;
//  Below this two views are not surely of places next to each other.
constexpr double SURE = 0.55;
//  The same for a stretch of which the story says where it begins: less ground
//  in common.
constexpr double SURE_JUMP = 0.3;
//  A picture this much unlike the last place is left out (a flash, a tree top
//  in the way).
constexpr double MAYBE = 0.45;

//  The player runs about 3.4 tiles a second. A roof or a tree top is nearer to
//  the camera than the ground, and seems to go faster.
constexpr double FASTEST = 6.0;
bool too_fast(const GroundPoint& way, double seconds){
    return way.length() > FASTEST * (seconds + 0.08);
}

struct Speed{
    GroundPoint tiles_a_second;
    bool known = false;
};

}

MeasuredWalk measure(
    const WalkSource& source, Frames& frames,
    std::vector<std::string>& report
){
    const std::string name = source.name;
    const std::vector<Stretch>& seconds = source.seconds;
    struct Picture{
        size_t index;
        size_t stretch;
        double second;
    };
    std::vector<Picture> pictures;
    size_t stretches = seconds.size();
    while (stretches > 0 && !seconds[stretches - 1].has_pictures()){
        stretches--;
    }
    for (size_t s = 0; s < stretches; s++){
        //  From a later second to an earlier one: the same way back.
        const double from = seconds[s].from;
        const double to = seconds[s].to;
        const bool back = from > to;
        for (size_t c = 0; c < frames.size(); c++){
            const size_t i = back ? frames.size() - 1 - c : c;
            const double second = frames.second(i);
            if (second >= std::min(from, to) && second <= std::max(from, to) && frames.view(i).has_ground()){
                pictures.push_back({i, s, back ? 2 * from - second : second});
            }
        }
    }
    if (pictures.size() < 2){
        throw std::runtime_error(name + ": no pictures.");
    }
    auto second = [&](size_t k){ return pictures[k].second; };
    //  The ground as it is written down.
    auto picture = [&](size_t k) -> const GroundView&{ return frames.view(pictures[k].index); };
    const bool water = std::find(WALKS_ON_WATER.begin(), WALKS_ON_WATER.end(), name) != WALKS_ON_WATER.end();
    std::vector<GroundView> without_waves;
    for (size_t k = 0; water && k < pictures.size(); k++){
        without_waves.emplace_back(picture(k).without_waves());
    }
    auto view = [&](size_t k) -> const GroundView&{
        return water ? without_waves[k] : picture(k);
    };

    //  Where each picture is. None: left out.
    std::vector<std::optional<GroundPoint>> at(pictures.size());
    at[0] = GroundPoint();

    //  The speed around a picture, from those of up to 0.7 second to one side
    //  of it.
    auto speed_before = [&](size_t k) -> Speed{
        for (size_t j = 0; j < k; j++){
            if (at[j] && at[k] && second(k) > second(j) && second(k) - second(j) <= 0.7){
                return {(*at[k] - *at[j]) * (1 / (second(k) - second(j))), true};
            }
        }
        return {};
    };
    auto speed_after = [&](size_t k) -> Speed{
        GroundPoint sum;
        size_t j = k;
        while (j + 1 < pictures.size() && second(j + 1) > second(k) && second(j + 1) - second(k) <= 0.7){
            const GroundView::Match match = view(j).match(view(j + 1), 8);
            if (match.score < SURE || too_fast(match.offset, second(j + 1) - second(j))){
                break;
            }
            sum = sum + match.offset;
            j++;
        }
        if (j == k){
            return {};
        }
        return {sum * (1 / (second(j) - second(k))), true};
    };

    //  The pictures that the next one is compared to: the last place, and the
    //  last picture after it.
    size_t place = 0;
    size_t last = 0;
    std::vector<size_t> places{0};
    for (size_t k = 1; k < pictures.size(); k++){
        GroundView::Match match = view(place).match(view(k), 8);
        size_t from = place;
        if (match.score < SURE && last != place){
            const GroundView::Match nearer = view(last).match(view(k), 8);
            if (nearer.score > match.score){
                match = nearer;
                from = last;
            }
        }
        const bool same_stretch = pictures[k].stretch == pictures[from].stretch;
        const bool jumps = !same_stretch
            && (seconds[pictures[k].stretch].right != 0 || seconds[pictures[k].stretch].up != 0);
        if (match.score >= MAYBE && !jumps && !(same_stretch && too_fast(match.offset, second(k) - second(from)))){
            if (match.score < SURE){
                char line[160];
                std::snprintf(line, sizeof(line), "%s: second %.2f is only %.2f like second %.2f",
                    name.c_str(), second(k), match.score, second(from));
                report.emplace_back(line);
            }
            at[k] = *at[from] + match.offset;
            last = k;
            if ((*at[k] - *at[place]).length() >= APART){
                if (from != place){
                    places.emplace_back(from);
                }
                if ((*at[k] - *at[places.back()]).length() >= APART * 0.5){
                    places.emplace_back(k);
                }
                place = places.back();
                last = k;
            }
            continue;
        }

        //  The next stretch often begins under the tree top where the last one
        //  ended: a picture a bit further on shows where it is.
        if (!same_stretch){
            GroundPoint way;
            GroundView::Match best;
            GroundPoint start;
            const Stretch& stretch = seconds[pictures[k].stretch];
            const bool jump = stretch.right != 0 || stretch.up != 0;
            for (size_t j = k; j < pictures.size() && pictures[j].stretch == pictures[k].stretch
                && second(j) - second(k) < 1.2; j++
            ){
                if (j > k){
                    const GroundView::Match step = view(j - 1).match(view(j), 8);
                    if (step.score < MAYBE || too_fast(step.offset, second(j) - second(j - 1))){
                        break;
                    }
                    way = way + step.offset;
                }
                for (size_t back : {last, place}){
                    const GroundPoint around = jump
                        ? *at[last] + GroundPoint{stretch.right, stretch.up} + way - *at[back]
                        : GroundPoint();
                    const GroundView::Match found = view(back).match(
                        view(j), jump ? 5 : 8,
                        (int)std::lround(around.x / GroundView::CELL), (int)std::lround(around.y / GroundView::CELL)
                    );
                    if (found.score > best.score){
                        best = found;
                        start = *at[back] + found.offset - way;
                    }
                }
            }
            if (best.score >= (jump ? SURE_JUMP : SURE)){
                char line[160];
                std::snprintf(line, sizeof(line), "%s: second %.2f goes on %.1f right and %.1f up of second %.2f, by a later picture (%.2f)",
                    name.c_str(), second(k), (start - *at[last]).x, (start - *at[last]).y, second(last), best.score);
                report.emplace_back(line);
                if (last != place){
                    places.emplace_back(last);
                }
                at[k] = start;
                places.emplace_back(k);
                place = k;
                last = k;
                continue;
            }
        }

        //  The roofs and tree tops that hide the ground do not move along with
        //  it. The player goes on at the speed of before and after them.
        size_t end = k;
        Speed after;
        while (end < pictures.size() && pictures[end].stretch == pictures[last].stretch){
            after = speed_after(end);
            if (after.known){
                break;
            }
            end++;
        }
        const Speed before = speed_before(last);
        const bool at_the_end = end >= pictures.size() || pictures[end].stretch != pictures[last].stretch;
        if (at_the_end && pictures[k].stretch == pictures[last].stretch && second(end - 1) - second(last) < 1){
            //  Only the last moment of this stretch: without it.
            char line[160];
            std::snprintf(line, sizeof(line), "%s: seconds %.2f to %.2f left out", name.c_str(), second(k), second(end - 1));
            report.emplace_back(line);
            k = end - 1;
            continue;
        }
        if (at_the_end || !after.known || second(end) - second(last) > 3){
            throw std::runtime_error(name + ": lost the way after second " + std::to_string(second(last)));
        }
        const double gap = second(end) - second(last);
        const GroundPoint v0 = before.known ? before.tiles_a_second : after.tiles_a_second;
        const GroundPoint v1 = after.tiles_a_second;
        char line[200];
        std::snprintf(line, sizeof(line), "%s: seconds %.2f to %.2f by the speed, from (%.1f, %.1f) to (%.1f, %.1f) tiles a second",
            name.c_str(), second(last), second(end), v0.x, v0.y, v1.x, v1.y);
        report.emplace_back(line);
        const GroundPoint start = *at[last];
        const double start_second = second(last);
        if (last != place){
            places.emplace_back(last);
        }
        for (size_t j = last + 1; j <= end; j++){
            const double t = second(j) - start_second;
            at[j] = start + v0 * t + (v1 - v0) * (t * t / (2 * gap));
            if ((*at[j] - *at[places.back()]).length() >= APART * 0.6 || j == end){
                places.emplace_back(j);
            }
        }
        place = end;
        last = end;
        k = end;
    }
    if (last != place && (*at[last] - *at[place]).length() > 0.15){
        places.emplace_back(last);
    }

    //  A place where each slide begins and ends, instead of those close to it.
    std::vector<bool> slides(pictures.size(), false);
    for (const Slide& slide : source.slides){
        size_t from = 0;
        size_t to = 0;
        for (size_t k = 0; k < pictures.size(); k++){
            const double real = frames.second(pictures[k].index);
            if (at[k] && std::abs(real - slide.from) < std::abs(frames.second(pictures[from].index) - slide.from)){
                from = k;
            }
            if (at[k] && std::abs(real - slide.to) < std::abs(frames.second(pictures[to].index) - slide.to)){
                to = k;
            }
        }
        if (from >= to){
            throw std::runtime_error(name + ": no pictures of a slide.");
        }
        for (const size_t k : {from, to}){
            std::erase_if(places, [&](size_t other){
                return other != 0 && other != from && !slides[other] && (*at[other] - *at[k]).length() < APART * 0.5
                    && std::abs(second(other) - second(k)) < 1;
            });
            if (std::find(places.begin(), places.end(), k) == places.end()){
                places.emplace_back(k);
            }
        }
        std::sort(places.begin(), places.end());
        for (size_t k = from; k < to; k++){
            slides[k] = true;
        }
    }

    MeasuredWalk ret;
    ret.name = name;
    for (size_t p = 0; p < places.size(); p++){
        const size_t k = places[p];
        if (p > 0 && pictures[k].stretch != pictures[places[p - 1]].stretch){
            //  No picture of the way between the two: its views are made of what
            //  the places near it show of the same ground.
            const GroundPoint from = *at[places[p - 1]];
            const GroundPoint way = *at[k] - from;
            const size_t parts = way.length() > 2 * APART ? (size_t)std::ceil(way.length() / APART) : 1;
            for (size_t c = 1; c < parts; c++){
                const GroundPoint here = from + way * ((double)c / (double)parts);
                std::vector<std::pair<GroundPoint, const GroundView*>> near_places;
                for (size_t i = p < 8 ? 0 : p - 8; i < std::min(places.size(), p + 8); i++){
                    near_places.emplace_back(*at[places[i]] - here, &picture(places[i]));
                }
                ret.places.push_back({
                    (int)std::lround(here.x * 100), (int)std::lround(here.y * 100),
                    GroundView::put_together(std::move(near_places)).to_text()
                });
            }
        }
        ret.places.push_back({
            (int)std::lround(at[k]->x * 100), (int)std::lround(at[k]->y * 100),
            picture(k).to_text(), slides[k]
        });
    }

    //  The end of which there is no picture.
    for (size_t s = stretches; s < seconds.size(); s++){
        const GroundPoint from = {ret.places.back().x / 100., ret.places.back().y / 100.};
        const GroundPoint way = {seconds[s].right, seconds[s].up};
        const size_t parts = std::max<size_t>(1, (size_t)std::ceil(way.length() / APART));
        for (size_t c = 1; c <= parts; c++){
            const GroundPoint here = from + way * ((double)c / (double)parts);
            std::vector<std::pair<GroundPoint, const GroundView*>> near_places;
            for (size_t i = places.size() < 8 ? 0 : places.size() - 8; i < places.size(); i++){
                near_places.emplace_back(*at[places[i]] - here, &picture(places[i]));
            }
            ret.places.push_back({
                (int)std::lround(here.x * 100), (int)std::lround(here.y * 100),
                GroundView::put_together(std::move(near_places)).to_text()
            });
        }
    }

    //  Where the player went somewhere and came back (to an item, or the wrong
    //  way), the walk goes straight on.
    auto apart = [&](size_t a, size_t b){
        return std::hypot(ret.places[a].x - ret.places[b].x, ret.places[a].y - ret.places[b].y) / 100;
    };
    for (size_t i = 0; i < ret.places.size(); i++){
        double along = 0;
        size_t cut_to = 0;
        double cut_along = 0;
        //  An arrow on the floor lets nobody off halfway.
        for (size_t j = i + 1; j < ret.places.size() && along < 16 && !ret.places[j - 1].slide; j++){
            along += apart(j - 1, j);
            if (along > 2.2 && apart(i, j) < 0.9){
                cut_to = j;
                cut_along = along;
            }
        }
        if (cut_to != 0){
            char line[160];
            std::snprintf(line, sizeof(line), "%s: %.1f tiles there and back again cut out, at (%.1f, %.1f)",
                name.c_str(), cut_along, ret.places[i].x / 100., ret.places[i].y / 100.);
            report.emplace_back(line);
            ret.places.erase(
                ret.places.begin() + (ptrdiff_t)i + 1, ret.places.begin() + (ptrdiff_t)cut_to
            );
        }
    }
    return ret;
}


}
}

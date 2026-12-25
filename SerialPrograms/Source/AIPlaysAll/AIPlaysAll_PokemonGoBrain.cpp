/*  AIPlaysAll Pokemon GO Brain (the looks at the map of the Pokémon GO bot)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include "AIPlaysAll_PokemonGoBrain.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Brain{


const double TH_POKEMON = 0.4;
const double TH_WEAK = 0.35;
const double TH_TILE = 0.5;
const int TILE = 650;
const int TILE_X[4] = {0, 325, 650, 975};
const int TILE_Y[3] = {700, 1025, 1250};
const int ZOOM_X0 = 200;
const int ZOOM_Y0 = 600;
const int ZOOM_X1 = 1400;
const int ZOOM_Y1 = 1700;


Thresholds default_thresholds(){
    Thresholds th;
    th.pokemon = TH_POKEMON;
    th.weak = TH_WEAK;
    th.tile = TH_TILE;
    th.vote = 0.25;
    return th;
}

std::vector<std::vector<Detection>> Detector::maps(const cv::Mat& img, const std::vector<cv::Rect>& boxes, double threshold, int top){
    std::vector<std::vector<Detection>> out;
    for (const cv::Rect& box : boxes){
        out.push_back(map(img, box, threshold, top));
    }
    return out;
}


Eyes::Eyes(Detector& detector)
    : th(default_thresholds())
    , m_detector(detector)
{}


namespace{

//  Two boxes with their middles within 100 pixels: the same Pokémon.
bool near_to(const Detection& a, const Detection& b){
    return std::abs(a.cx - b.cx) < 100 && std::abs(a.cy - b.cy) < 100;
}

//  A PokéStop, of whatever kind (blue, purple, Team GO Rocket)?
bool is_stop(const Detection& o){
    return o.label.find("pokestop") != std::string::npos;
}

bool pokemon_near(const std::vector<Detection>& res, const Detection& o){
    for (const Detection& r : res){
        if (r.label == "pokemon" && near_to(r, o)){
            return true;
        }
    }
    return false;
}

}


cv::Rect Eyes::inside(const cv::Mat& img, const Box& box){
    return cv::Rect(box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0) & cv::Rect(0, 0, img.cols, img.rows);
}

//  What an enlarged look (a part of the screen) found: every Pokémon and PokéStop goes to `raw`, the Pokémon that are sure enough are the hits.
//  (The PokéStops since 24 December 2026: the disc of a stop turns round, and seen from the side the look at the whole screen misses it.)
std::vector<Eyes::Hit> Eyes::hits_of(const std::vector<Detection>& found, const Box& box, char source){
    std::vector<Hit> hits;
    for (const Detection& o : found){
        const bool pokemon = o.label == "pokemon";
        if (!pokemon && !is_stop(o)){
            continue;
        }
        Detection moved = o;
        moved.cx += box.x0;
        moved.cy += box.y0;
        raw.push_back(RawHit{moved, source});
        if (pokemon && o.score >= th.weak){
            hits.push_back(Hit{moved, box});
        }
    }
    return hits;
}


//  The PokéStops that a look at a new picture found go to `raw` too: the camera stands still between the pictures, the disc of a stop does not.
void Eyes::keep_stops(const std::vector<Detection>& found, const Box& box){
    for (const Detection& o : found){
        if (o.score >= 0.2 && is_stop(o)){
            Detection moved = o;
            moved.cx += box.x0;
            moved.cy += box.y0;
            raw.push_back(RawHit{moved, 'n'});
        }
    }
}


std::vector<Detection> Eyes::map_objects(const cv::Mat& img, bool tiles){
    m_src.clear();
    raw.clear();

    std::vector<Detection> res;
    std::vector<Hit> zoom;
    if (!m_seen_img.empty() && m_seen_img.data == img.data && m_seen_img.rows == img.rows && m_seen_img.cols == img.cols){
        //  the same screenshot: the quick look is reused
        res = m_seen_whole;
        zoom = m_seen_zoom;
        raw = m_seen_raw;
    }else{
        const Box middle{ZOOM_X0, ZOOM_Y0, ZOOM_X1, ZOOM_Y1};
        std::vector<std::vector<Detection>> looks = m_detector.maps(img, {cv::Rect(0, 0, img.cols, img.rows), inside(img, middle)}, 0.2, 10);
        res = std::move(looks[0]);
        for (const Detection& o : res){
            raw.push_back(RawHit{o, 'w'});
        }
        zoom = hits_of(looks[1], middle, 'z');
        m_seen_img = img;
        m_seen_whole = res;
        m_seen_zoom = zoom;
        m_seen_raw = raw;
    }

    //  something that could be a Pokémon (a weak hit in the whole screen or the enlarged look)?
    hint = !zoom.empty();
    for (const Detection& r : res){
        if (r.label == "pokemon" && r.score >= 0.2){
            hint = true;
            break;
        }
    }
    for (const Hit& h : zoom){
        if (h.found.score >= th.pokemon && !pokemon_near(res, h.found)){
            res.push_back(h.found);
            m_src[{h.found.cx, h.found.cy}] = h.box;
        }
    }

    if (tiles){
        //  the thorough (slower) scan in overlapping square tiles; a real Pokémon is seen in several looks
        std::vector<Hit> hits = zoom;
        std::vector<Box> parts;
        std::vector<cv::Rect> boxes;
        for (int y0 : TILE_Y){
            for (int x0 : TILE_X){
                parts.push_back(Box{x0, y0, x0 + TILE, y0 + TILE});
                boxes.push_back(inside(img, parts.back()));
            }
        }
        const std::vector<std::vector<Detection>> looks = m_detector.maps(img, boxes, 0.2, 10);
        for (size_t c = 0; c < parts.size(); c++){
            for (const Hit& h : hits_of(looks[c], parts[c], 't')){
                hits.push_back(h);
            }
        }
        std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b){ return a.found.score > b.found.score; });
        while (!hits.empty()){
            const Hit first = hits.front();
            size_t group = 0;
            std::vector<Hit> rest;
            for (const Hit& h : hits){
                if (near_to(h.found, first.found)){
                    group++;
                }else{
                    rest.push_back(h);
                }
            }
            hits.swap(rest);
            if (group >= 2 && first.found.score >= th.tile && !pokemon_near(res, first.found)){
                res.push_back(first.found);
                m_src[{first.found.cx, first.found.cy}] = first.box;
            }
        }
    }

    std::stable_sort(res.begin(), res.end(), [](const Detection& a, const Detection& b){ return a.score > b.score; });
    return res;
}


std::optional<Seen> Eyes::vote_look(const cv::Mat& img, int x, int y, double threshold){
    std::vector<Box> boxes{Box{0, 0, img.cols, img.rows}};
    if (ZOOM_X0 <= x && x < ZOOM_X1 && ZOOM_Y0 <= y && y < ZOOM_Y1){
        boxes.push_back(Box{ZOOM_X0, ZOOM_Y0, ZOOM_X1, ZOOM_Y1});
    }
    std::vector<cv::Rect> parts;
    for (const Box& b : boxes){
        parts.push_back(inside(img, b));
    }
    const std::vector<std::vector<Detection>> looks = m_detector.maps(img, parts, std::min(threshold, 0.2), 10);
    std::optional<Seen> best;
    for (size_t c = 0; c < boxes.size(); c++){
        const Box& b = boxes[c];
        keep_stops(looks[c], b);
        for (const Detection& o : looks[c]){
            const int ox = o.cx + b.x0;
            const int oy = o.cy + b.y0;
            if (o.label == "pokemon" && o.score >= threshold && std::abs(ox - x) < 150 && std::abs(oy - y) < 150
                && (!best.has_value() || o.score > best->score)){
                best = Seen{o.score, ox, oy, o.w, o.h};
            }
        }
    }
    return best;
}


std::optional<Seen> Eyes::second_look(const cv::Mat& img, int x, int y){
    const Box full{0, 0, img.cols, img.rows};
    Box box = full;
    const auto at = m_src.find({x, y});
    if (at != m_src.end()){
        box = at->second;
    }
    second_best = 0.0;
    std::vector<std::pair<Box, double>> looks;
    looks.push_back({box, 0.35});
    if (!(box == full)){
        looks.push_back({full, 0.3});
    }
    for (const auto& one : looks){
        const Box& b = one.first;
        const double bar = one.second;
        std::vector<Seen> near;
        const std::vector<Detection> look = m_detector.map(img, inside(img, b), 0.15, 10);
        keep_stops(look, b);
        for (const Detection& o : look){
            if (o.label == "pokemon" && std::abs(o.cx + b.x0 - x) < 150 && std::abs(o.cy + b.y0 - y) < 150){
                near.push_back(Seen{o.score, o.cx + b.x0, o.cy + b.y0, o.w, o.h});
            }
        }
        //  (max() of tuples: the surest, then the one most to the right, the lowest, the widest, the highest)
        auto better = [](const Seen& a, const Seen& c){
            return std::tie(a.score, a.x, a.y, a.w, a.h) > std::tie(c.score, c.x, c.y, c.w, c.h);
        };
        if (!near.empty()){
            double best = near.front().score;
            for (const Seen& n : near){
                best = std::max(best, n.score);
            }
            second_best = std::max(second_best, best);
        }
        std::optional<Seen> good;
        for (const Seen& n : near){
            if (n.score >= bar && (!good.has_value() || better(n, *good))){
                good = n;
            }
        }
        if (good.has_value()){
            return good;
        }
    }
    return std::nullopt;
}


}
}
}
}

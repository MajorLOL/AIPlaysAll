/*  FRLG Story Generator: log_video_check.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the logs of AutoStory runs say about the video: does the picture
 *  fall behind while a stream runs, and do the frames keep coming?
 *
 *  1. The delay. For every walk the log has the d-pad press ("issue_dpad():
 *     left, delay = ..., hold = ...") and the moment the walk was seen
 *     finished in the video ("Walked left: 4 of 4 - ..."). For equal walks
 *     (as many tiles, the same hold) the time between the end of the hold
 *     and that moment is the same, plus how late the picture is. So: per
 *     video stream (from one "Starting Camera" to the next), per hour since
 *     it started, the median of that time against the stream's own median
 *     for equal walks. A stream that falls behind shows as a number that
 *     grows with the hours.
 *
 *  2. The frames. Once a minute the video source reports how many frames
 *     came in: "VideoSource::report_source_frame(): Count = 3,601".
 *
 *  The same log given twice, grown in between, counts once.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <tuple>
#include "Json.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

//  A time of the log in microseconds (datetime without a time zone).
using Stamp = long long;

long long days_from_civil(int y, int m, int d){
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

bool digits(const std::string& s, size_t p, size_t n){
    if (p + n > s.size()) return false;
    for (size_t i = p; i < p + n; i++){
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}
int num(const std::string& s, size_t p, size_t n){
    return std::atoi(s.substr(p, n).c_str());
}

//  ^\ufeff?(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)\.(\d{6}) - \[([^\]]*)\]: (.*)$
bool parse_line(const std::string& line, std::string& second, Stamp& stamp, std::string& body){
    size_t p = 0;
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) p = 3;
    if (!digits(line, p, 4) || line.size() < p + 26) return false;
    const char* shape = "dddd-dd-dd dd:dd:dd.dddddd";
    for (size_t i = 0; i < 26; i++){
        char c = line[p + i];
        if (shape[i] == 'd'){
            if (c < '0' || c > '9') return false;
        }else if (c != shape[i]){
            return false;
        }
    }
    if (line.compare(p + 26, 4, " - [") != 0) return false;
    size_t close = line.find(']', p + 30);
    if (close == std::string::npos || line.compare(close, 3, "]: ") != 0) return false;
    second = line.substr(p, 19);
    int y = num(line, p, 4), mo = num(line, p + 5, 2), d = num(line, p + 8, 2);
    int h = num(line, p + 11, 2), mi = num(line, p + 14, 2), s = num(line, p + 17, 2);
    long long us = num(line, p + 20, 6);
    stamp = ((days_from_civil(y, mo, d) * 24 + h) * 60 + mi) * 60 + s;
    stamp = stamp * 1000000 + us;
    body = line.substr(close + 3);
    return true;
}

bool word_char(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
//  \w+ at p: its end, or p.
size_t word_end(const std::string& s, size_t p){
    while (p < s.size() && word_char(s[p])) p++;
    return p;
}
size_t digit_end(const std::string& s, size_t p){
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') p++;
    return p;
}

double total_seconds(Stamp a, Stamp b){
    return (double)(a - b) / 1000000.0;
}

double median(std::vector<double> v){
    std::sort(v.begin(), v.end());
    size_t n = v.size();
    if (n % 2 == 1) return v[n / 2];
    return (v[n / 2 - 1] + v[n / 2]) / 2;
}

//  Python's sum() of floats (Neumaier's compensated sum, Python 3.12 on).
double py_sum(const std::vector<double>& v){
    double f = 0.0, c = 0.0;
    for (double x : v){
        double t = f + x;
        if (std::fabs(f) >= std::fabs(x)){
            c += (f - t) + x;
        }else{
            c += (x - t) + f;
        }
        f = t;
    }
    if (c != 0 && std::isfinite(c)) f += c;
    return f;
}

std::string stamp_text(Stamp t){
    long long secs = t / 1000000;
    long long days = secs / 86400;
    long long rest = secs % 86400;
    if (rest < 0){
        rest += 86400;
        days--;
    }
    //  civil_from_days
    long long z = days + 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = yoe + era * 400;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    long long d = doy - (153 * mp + 2) / 5 + 1;
    long long m = mp + (mp < 10 ? 3 : -9);
    y += m <= 2;
    return fmt("%04lld-%02lld-%02lld %02lld:%02lld", y, m, d, rest / 3600, rest % 3600 / 60);
}

template <typename K, typename V>
V& get_or_add(std::vector<std::pair<K, V>>& v, const K& key){
    for (auto& x : v){
        if (x.first == key) return x.second;
    }
    v.emplace_back(key, V());
    return v.back().second;
}

struct Walk{ int tiles; int hold; double after; };
using Streams = std::vector<std::pair<Stamp, std::vector<std::pair<Stamp, Walk>>>>;
using Minutes = std::vector<std::pair<std::string, int>>;

void read(const std::string& path, Streams& streams, Minutes& minutes){
    std::string text = read_file(path);
    bool have_camera = false;
    Stamp camera = 0;
    bool have_press = false;
    Stamp pressed = 0;
    std::string direction;
    int hold = 0;
    size_t p = 0;
    while (p < text.size()){
        //  Lines as Python's text mode sees them: \n, \r\n or \r.
        size_t e = text.find_first_of("\r\n", p);
        std::string line = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (e == std::string::npos){
            p = text.size();
        }else{
            p = e + (text[e] == '\r' && e + 1 < text.size() && text[e + 1] == '\n' ? 2 : 1);
        }
        if (line.find("issue_dpad") == std::string::npos && line.find("Walked ") == std::string::npos
            && line.find("Starting Camera") == std::string::npos && line.find("report_source_frame") == std::string::npos){
            continue;
        }
        std::string second, body;
        Stamp stamp;
        if (!parse_line(line, second, stamp, body)) continue;
        if (body.rfind("Starting Camera", 0) == 0){
            camera = stamp;
            have_camera = true;
            have_press = false;
            get_or_add(streams, camera);
            continue;
        }
        //  ^VideoSource::report_source_frame\(\): Count = ([\d,]+)
        const std::string frames = "VideoSource::report_source_frame(): Count = ";
        if (body.rfind(frames, 0) == 0){
            size_t q = frames.size();
            while (q < body.size() && ((body[q] >= '0' && body[q] <= '9') || body[q] == ',')) q++;
            if (q > frames.size()){
                std::string n;
                for (char c : body.substr(frames.size(), q - frames.size())){
                    if (c != ',') n += c;
                }
                get_or_add(minutes, second) = std::atoi(n.c_str());
                continue;
            }
        }
        //  ^issue_dpad\(\): (\w+), delay = (\d+)ms, hold = (\d+)ms
        const std::string dpad = "issue_dpad(): ";
        if (body.rfind(dpad, 0) == 0){
            size_t w = word_end(body, dpad.size());
            if (w > dpad.size() && body.compare(w, 10, ", delay = ") == 0){
                size_t a = digit_end(body, w + 10);
                if (a > w + 10 && body.compare(a, 11, "ms, hold = ") == 0){
                    size_t b = digit_end(body, a + 11);
                    if (b > a + 11 && body.compare(b, 2, "ms") == 0){
                        have_press = true;
                        pressed = stamp;
                        direction = body.substr(dpad.size(), w - dpad.size());
                        hold = std::atoi(body.substr(a + 11, b - a - 11).c_str());
                        continue;
                    }
                }
            }
        }
        //  ^Walked (\w+): (\d+) of (\d+) -
        const std::string walked = "Walked ";
        if (body.rfind(walked, 0) == 0 && have_press && have_camera){
            size_t w = word_end(body, walked.size());
            if (w == walked.size() || body.compare(w, 2, ": ") != 0) continue;
            size_t a = digit_end(body, w + 2);
            if (a == w + 2 || body.compare(a, 4, " of ") != 0) continue;
            size_t b = digit_end(body, a + 4);
            if (b == a + 4 || body.compare(b, 3, " - ") != 0) continue;
            have_press = false;
            std::string dir = body.substr(walked.size(), w - walked.size());
            std::string got = body.substr(w + 2, a - w - 2);
            std::string of = body.substr(a + 4, b - a - 4);
            if (dir != direction || got != of) continue;    //  another direction, or not the whole run
            double after = total_seconds(stamp, pressed) * 1000.0 - hold;
            if (0 <= after && after <= 15000){
                get_or_add(get_or_add(streams, camera), pressed) = Walk{std::atoi(got.c_str()), hold, after};
            }
        }
    }
}

}


int log_video_check_main(const std::vector<std::string>& argv){
    if (argv.empty()){
        std::printf("Usage: frlg_storygen log-video-check SerialPrograms.log [more logs ...]\n");
        return 1;
    }
    Streams streams;
    Minutes minutes;
    for (const auto& path : argv){
        read(path, streams, minutes);
    }

    std::printf("1. The delay, per video stream\n");
    struct Row{ double span; Stamp camera; size_t count; std::vector<std::pair<long long, double>> medians; };
    std::vector<Row> rows;
    for (const auto& s : streams){
        Stamp camera = s.first;
        std::vector<std::pair<std::pair<int, int>, std::vector<std::pair<Stamp, double>>>> groups;
        for (const auto& w : s.second){
            get_or_add(groups, std::make_pair(w.second.tiles, w.second.hold)).emplace_back(w.first, w.second.after);
        }
        std::vector<std::pair<double, double>> against;
        for (const auto& g : groups){
            if (g.second.size() < 20) continue;
            std::vector<double> afters;
            for (const auto& x : g.second) afters.push_back(x.second);
            double med = median(afters);
            for (const auto& x : g.second){
                against.emplace_back(total_seconds(x.first, camera) / 3600.0, x.second - med);
            }
        }
        if (against.size() < 100) continue;
        std::vector<std::pair<long long, std::vector<double>>> hours;
        for (const auto& a : against){
            get_or_add(hours, (long long)a.first).push_back(a.second);
        }
        std::vector<std::pair<long long, double>> medians;
        for (const auto& h : hours){
            if (h.second.size() >= 15) medians.emplace_back(h.first, median(h.second));
        }
        if (medians.size() >= 2){
            double span = against[0].first;
            for (const auto& a : against) span = std::max(span, a.first);
            rows.push_back(Row{span, camera, against.size(), medians});
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b){
        if (a.span != b.span) return a.span > b.span;
        return a.camera > b.camera;
    });
    std::vector<double> every;
    for (const Row& r : rows){
        for (const auto& m : r.medians) every.push_back(m.second);
        auto sorted = r.medians;
        std::sort(sorted.begin(), sorted.end());
        std::string cols;
        for (size_t i = 0; i < sorted.size(); i++){
            if (i) cols += " ";
            cols += fmt("%lldh:%+.0f", sorted[i].first, sorted[i].second);
        }
        std::printf("   camera started %s, last walk %5.1f h later, %5d walks | %s\n",
            stamp_text(r.camera).c_str(), r.span, (int)r.count, cols.c_str());
    }
    if (!every.empty()){
        int with_walks = 0;
        for (const auto& s : streams){
            if (!s.second.empty()) with_walks++;
        }
        std::vector<double> spans;
        for (const Row& r : rows) spans.push_back(r.span);
        std::printf("   %d of the %d streams with walks had enough equal walks in two or more hours: %.0f hours together.\n",
            (int)rows.size(), with_walks, py_sum(spans));
        int in5 = 0, in10 = 0;
        double largest = 0;
        for (size_t i = 0; i < every.size(); i++){
            double a = std::fabs(every[i]);
            if (a <= 5) in5++;
            if (a <= 10) in10++;
            if (i == 0 || a > largest) largest = a;
        }
        std::printf("   %d hourly medians: %d within 5 ms of the stream's own, %d within 10 ms, the largest %.0f ms.\n",
            (int)every.size(), in5, in10, largest);
    }else{
        std::printf("   not enough walks in these logs\n");
    }

    std::printf("\n2. The frames, per day (3,600 a minute is 60 a second)\n");
    std::map<std::string, std::vector<int>> days;
    for (const auto& m : minutes){
        days[m.first.substr(0, 10)].push_back(m.second);
    }
    std::printf("   day          minutes   under 3,500   under 3,590    lowest\n");
    for (const auto& d : days){
        int u3500 = 0, u3590 = 0;
        int lowest = d.second[0];
        for (int c : d.second){
            if (c < 3500) u3500++;
            if (c < 3590) u3590++;
            lowest = std::min(lowest, c);
        }
        std::printf("   %s   %6d   %10d   %10d   %7d\n", d.first.c_str(), (int)d.second.size(), u3500, u3590, lowest);
    }
    return 0;
}


}
}
}

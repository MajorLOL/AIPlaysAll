/*  AIPlaysAll New Rooms
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The new look of the main window: the cross of a controller is the menu.
 *  Its middle is "Now" (all that plays), up "Games", right "Together" (the
 *  stream, co-op and trading between two Switches), down "Runs", left
 *  "Devices". Next to it one line to say what you want (Ctrl+K), and the
 *  consoles that play now. Each of them is a page (a room) of the Canvas.
 *
 *  Only AIPlaysAll_Setup.cpp includes this file, inside its own unnamed
 *  namespace and after the pages it builds on: the pictures, the running, the
 *  options and the error card of a program are those of ProgramsPage, the
 *  panels are the ones there were. New here is only what is on the screen.
 *
 *  The rooms are drawn at 1600 x 900 (Kit), the Canvas at 1920 x 1080: every
 *  place given to the Canvas is that of the room times 1.2.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_NewRooms_H
#define PokemonAutomation_AIPlaysAll_NewRooms_H


//  ---------------------------------------------------------------------
//  Colors, night and day
//  ---------------------------------------------------------------------

struct Skin{
    bool dark;
    QColor bg, side, panel, ctl, line, tx, mut, dim;
};
const Skin& skin_of(bool dark){
    static const Skin NIGHT{
        true, QColor(0x0d, 0x0e, 0x11), QColor(0x15, 0x17, 0x1b), QColor(0x1a, 0x1c, 0x21), QColor(0x2a, 0x2e, 0x36),
        QColor(0x2b, 0x2f, 0x37), QColor(0xf1, 0xf2, 0xf4), QColor(0xa2, 0xa8, 0xb3), QColor(0x7c, 0x84, 0x90)
    };
    static const Skin DAY{
        false, QColor(0xec, 0xee, 0xf2), QColor(0xdf, 0xe3, 0xe9), QColor(0xff, 0xff, 0xff), QColor(0xd9, 0xde, 0xe6),
        QColor(0xcb, 0xd1, 0xdb), QColor(0x14, 0x16, 0x1a), QColor(0x52, 0x59, 0x66), QColor(0x72, 0x7a, 0x87)
    };
    return dark ? NIGHT : DAY;
}
const Skin& skin(){
    return skin_of(theme_colors().dark);
}
const QColor NEW_BLUE(0x4c, 0x8d, 0xff);
const QColor NEW_AI(0xe8, 0x87, 0x5b);
const QColor NEW_OK(0x5c, 0xc9, 0x8a);
const QColor NEW_WARN(0xe9, 0xb9, 0x49);
const QColor NEW_BAD(0xef, 0x6a, 0x6a);
const QColor NEW_LIVE(0xe5, 0x48, 0x4d);
const QColor NEW_ON_BLUE(0x07, 0x14, 0x2e);

constexpr double KIT = 1.2;             //  a room is 1600 x 900
constexpr double SIDE_W = 268;          //  the bar with the cross
constexpr const char* TRADE_PROGRAM = "Trade Between Two Switches";


//  ---------------------------------------------------------------------
//  Icons: lines on a field of 24 x 24 ("m-...": a machine, 64 x 58)
//  ---------------------------------------------------------------------

//  A path as in an SVG file: M L H V C A Z, in capitals (a place) and in small
//  letters (from where the pen is).
class IconPath{
public:
    explicit IconPath(const QString& text)
        : m_text(text)
    {}
    QPainterPath read(){
        QPointF pen;
        QPointF begin;
        QChar command = 'M';
        while (true){
            skip();
            if (m_at >= m_text.size()){
                break;
            }
            if (m_text[m_at].isLetter()){
                command = m_text[m_at++];
            }else if (command == 'M'){
                command = 'L';
            }else if (command == 'm'){
                command = 'l';
            }
            const bool from_here = command.isLower();
            const QPointF base = from_here ? pen : QPointF();
            switch (command.toUpper().unicode()){
            case 'M':
                pen = base + point();
                begin = pen;
                m_path.moveTo(pen);
                break;
            case 'L':
                pen = base + point();
                m_path.lineTo(pen);
                break;
            case 'H':
                pen.setX(base.x() + number());
                m_path.lineTo(pen);
                break;
            case 'V':
                pen.setY(base.y() + number());
                m_path.lineTo(pen);
                break;
            case 'C':{
                const QPointF one = base + point();
                const QPointF two = base + point();
                pen = base + point();
                m_path.cubicTo(one, two, pen);
                break;
            }
            case 'A':{
                const double radius = number();
                (void)number();
                (void)number();
                const bool large = flag();
                const bool sweep = flag();
                const QPointF end = base + point();
                arc(pen, end, radius, large, sweep);
                pen = end;
                break;
            }
            case 'Z':
                m_path.closeSubpath();
                pen = begin;
                break;
            default:
                return m_path;
            }
        }
        return m_path;
    }

private:
    void skip(){
        while (m_at < m_text.size() && (m_text[m_at] == ' ' || m_text[m_at] == ',')){
            m_at++;
        }
    }
    double number(){
        skip();
        const qsizetype start = m_at;
        bool dot = false;
        if (m_at < m_text.size() && m_text[m_at] == '-'){
            m_at++;
        }
        while (m_at < m_text.size() && (m_text[m_at].isDigit() || (m_text[m_at] == '.' && !dot))){
            dot |= m_text[m_at] == '.';
            m_at++;
        }
        if (m_at == start){
            m_at++;     //  Not a number: on, or it never ends.
            return 0;
        }
        return m_text.mid(start, m_at - start).toDouble();
    }
    bool flag(){
        skip();
        return m_at < m_text.size() && m_text[m_at++] == '1';
    }
    QPointF point(){
        const double x = number();
        const double y = number();
        return QPointF(x, y);
    }
    //  A part of a circle from "a" to "b".
    void arc(const QPointF& a, const QPointF& b, double radius, bool large, bool sweep){
        const QPointF half = (b - a) / 2.0;
        const double d = std::hypot(half.x(), half.y());
        if (d < 0.0001){
            return;
        }
        const double r = std::max(radius, d);
        const double h = std::sqrt(std::max(0.0, r * r - d * d)) * (large == sweep ? 1.0 : -1.0);
        const QPointF center = (a + b) / 2.0 + QPointF(half.y(), -half.x()) / d * h;
        constexpr double PI = 3.14159265358979;
        const double from = std::atan2(a.y() - center.y(), a.x() - center.x());
        double to = std::atan2(b.y() - center.y(), b.x() - center.x());
        if (sweep && to < from){
            to += 2 * PI;
        }else if (!sweep && to > from){
            to -= 2 * PI;
        }
        const int steps = 24;
        for (int c = 1; c <= steps; c++){
            const double angle = from + (to - from) * c / steps;
            m_path.lineTo(center.x() + r * std::cos(angle), center.y() + r * std::sin(angle));
        }
    }

    QString m_text;
    qsizetype m_at = 0;
    QPainterPath m_path;
};

struct IconPart{
    bool filled = false;
    QPainterPath path;
};
const std::vector<IconPart>& icon_parts(const QString& name){
    static const char* const TABLE[][2] = {
        {"play", "p1M8 5.5v13l11-6.5z"},
        {"stop", "r16 6 12 12 2.5"},
        {"search", "c011 11 6.5|p0M16 16l4.5 4.5"},
        {"pad", "p0M7 7h10a5 5 0 0 1 5 5.5c0 5-3.6 6-5.2 3.2L16 14H8l-.8 1.7C5.6 18.5 2 17.5 2 12.5A5 5 0 0 1 7 7z|p0M7.5 9.5v3M6 11h3M16 11h.01"},
        {"snd", "p0M4 9.5v5h3.5L12 18V6L7.5 9.5z|p0M15.5 9a4 4 0 0 1 0 6M18 6.5a8 8 0 0 1 0 11"},
        {"big", "p0M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"},
        {"shot", "r03 7 18 13 3|c012 13.5 3.5|p0M8.5 7l1.5-3h4l1.5 3"},
        {"copy", "r08 8 12 12 2.5|p0M16 8V6.5A2.5 2.5 0 0 0 13.5 4h-7A2.5 2.5 0 0 0 4 6.5v7A2.5 2.5 0 0 0 6.5 16H8"},
        {"back", "p0M15 5l-7 7 7 7"},
        {"gear", "c012 12 3.2|p0M12 3v3M12 18v3M3 12h3M18 12h3M5.6 5.6l2.2 2.2M16.2 16.2l2.2 2.2M18.4 5.6l-2.2 2.2M7.8 16.2l-2.2 2.2"},
        {"live", "c112 12 2.5|p0M7.5 7.5a6.4 6.4 0 0 0 0 9M16.5 7.5a6.4 6.4 0 0 1 0 9M4.5 4.5a10.6 10.6 0 0 0 0 15M19.5 4.5a10.6 10.6 0 0 1 0 15"},
        {"plus", "p0M12 5v14M5 12h14"},
        {"ok", "p0M5 12.5l4.5 4.5L19 7.5"},
        {"warn", "p0M12 4l9 16H3z|p0M12 10v4M12 17v.01"},
        {"star", "p0M12 3.5l2.6 5.5 6 .8-4.4 4.2 1.1 6-5.3-2.9L6.7 20l1.1-6L3.4 9.8l6-.8z"},
        {"lock", "r05 11 14 9 2.5|p0M8 11V8a4 4 0 0 1 8 0v3"},
        {"sun", "c012 12 4|p0M12 3v2M12 19v2M3 12h2M19 12h2M5.6 5.6L7 7M17 17l1.4 1.4M18.4 5.6L17 7M7 17l-1.4 1.4"},
        {"down", "p0M7 10l5 5 5-5"},
        {"m-handheld", "r04 14 56 28 7|p0M16 14v28M48 14v28M8 22h4M10 20v4M54 21h.1M54 32h.1M9 33h2"},
        {"m-dock", "r08 10 48 26 4|p0M4 40h56v8H4z"},
        {"m-phone", "r021 6 22 46 5|p0M29 47h6"},
        {"m-tower", "p0M22 6c4 12 4 32 0 46M42 6c-4 12-4 32 0 46M25 8h14M25 50h14M29 14v30M35 14v30"},
        {"m-box", "r06 18 52 22 3|p0M12 29h18M46 29h4"},
        {"m-cube", "r018 8 28 42 3|c032 17 4|p0M24 44h6"},
        {"m-n64", "p0M6 24c10-8 42-8 52 0l-2 16H8zM14 40v6h8v-6M42 40v6h8v-6M24 18v-6h16v6M16 32h.1M24 32h.1M40 32h.1M48 32h.1"},
        {"m-ps1", "r08 10 48 38 4|c032 27 12|c032 27 3|p0M13 42h8M43 42h8"},
        {"m-ps2", "r022 4 22 50 1|p0M30 4v50M34 12h6M34 17h6"},
        {"m-dream", "r08 12 48 36 5|c032 28 11|p0M15 42h.1M21 42h.1M43 42h.1M49 42h.1M29.5 31l2.5-5 2.5 5z"},
        {"m-vita", "r03 15 58 26 13|r017 18 30 20 1|p0M8 28h5M51 28h5"},
        {"m-clam", "r014 5 36 22 3|r014 30 36 22 3|p0M22 10h20v12H22zM25 35h14v12H25M18 41h3M43 41h3"},
        {"m-deck", "r02 15 60 27 9|r016 19 32 19 1|p0M8 24h3M53 24h3"},
        {"m-wiiu", "r04 13 56 30 8|r017 18 30 20 1|p0M10 22h.1M54 22h.1"},
        {"m-retro", "p0M8 22h48l3 18H5z|p0M22 22v-6h20v6M14 33h6M44 33h6"},
        {"m-gb", "r019 5 26 48 3|r023 10 18 15 1|p0M26 34v6M23 37h6M38 35h.1M36 39h.1"},
        {"m-old", "r05 16 54 26 4|p0M5 25h22l6 5 6-5h20M32 30v12"},
        {"m-board", "r018 6 28 46 3|r024 13 16 14 1|p0M28 6v-3h8v3M14 16h4M14 24h4M14 32h4M14 40h4M46 16h4M46 24h4M46 32h4M46 40h4M26 38h.1M32 38h.1M38 38h.1"},
        {"m-card", "r08 17 48 24 6|p0M4 29h4M56 29h4M16 29h16M44 29h.1"},
        {"m-pc", "r08 8 48 31 3|p0M32 39v8M22 48h20"},
        {"swap", "p0M4 8h15M15 4l4 4-4 4M20 16H5M9 12l-4 4 4 4"},
        {"pencil", "p0M4 20l1-4.5L16 4.5l3.5 3.5L8.5 19z"},
        {"close", "p0M6 6l12 12M18 6L6 18"},
        {"forward", "p0M9 5l7 7-7 7"},
        {"globe", "c012 12 8.5|p0M3.5 12h17M12 3.5c3 3 3 14 0 17M12 3.5c-3 3-3 14 0 17"},
        {"moon", "p0M19 14.5A8 8 0 0 1 9.5 5 8 8 0 1 0 19 14.5z"},
        {"more", "p0M6 12h.1M12 12h.1M18 12h.1"},
        {"ball", "c012 12 8.5|c012 12 2.8|p0M3.5 12h5.7M14.8 12h5.7"},
        {"chat", "p0M4 6.5A2.5 2.5 0 0 1 6.5 4h11A2.5 2.5 0 0 1 20 6.5v7a2.5 2.5 0 0 1-2.5 2.5H11l-5 4v-4A2 2 0 0 1 4 14z"},
    };
    static std::map<QString, std::vector<IconPart>> read;
    const auto found = read.find(name);
    if (found != read.end()){
        return found->second;
    }
    std::vector<IconPart>& parts = read[name];
    for (const auto& row : TABLE){
        if (name != QLatin1String(row[0])){
            continue;
        }
        const QStringList texts = QString::fromLatin1(row[1]).split('|');
        for (const QString& text : texts){
            IconPart part;
            part.filled = text[1] == '1';
            const QString rest = text.mid(2);
            if (text[0] == 'p'){
                part.path = IconPath(rest).read();
            }else{
                const QStringList numbers = rest.split(' ');
                if (text[0] == 'c'){
                    const double r = numbers[2].toDouble();
                    part.path.addEllipse(QPointF(numbers[0].toDouble(), numbers[1].toDouble()), r, r);
                }else{
                    part.path.addRoundedRect(
                        QRectF(numbers[0].toDouble(), numbers[1].toDouble(), numbers[2].toDouble(), numbers[3].toDouble()),
                        numbers[4].toDouble(), numbers[4].toDouble()
                    );
                }
            }
            parts.push_back(std::move(part));
        }
    }
    return parts;
}
//  "size": the width of its field on the screen.
void draw_icon(QPainter& painter, const QString& name, const QPointF& center, double size, const QColor& color, double width = 2.0, bool fill = false){
    const bool machine = name.startsWith("m-");
    const double field_w = machine ? 64.0 : 24.0;
    const double field_h = machine ? 58.0 : 24.0;
    const double scale = size / field_w;
    painter.save();
    painter.translate(center.x() - field_w * scale / 2.0, center.y() - field_h * scale / 2.0);
    painter.scale(scale, scale);
    const QPen pen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    for (const IconPart& part : icon_parts(name)){
        painter.setPen(pen);
        painter.setBrush(part.filled || fill ? QBrush(color) : QBrush(Qt::NoBrush));
        painter.drawPath(part.path);
    }
    painter.restore();
}


//  ---------------------------------------------------------------------
//  The picture of a game: 64 x 40 dots, made here (nothing of the games)
//  ---------------------------------------------------------------------

struct GameArt{
    const char* word;       //  in the name of the game
    const char* kind;
    QRgb colors[4];
};
const GameArt& game_art(const QString& game){
    static const GameArt TABLE[] = {
        {"FireRed",         "wood",  {0xfff3c08a, 0xff7fb567, 0xff2f7a4c, 0xfffff0c9}},
        {"Ruby",            "sea",   {0xff7ccbc4, 0xff2f8f9c, 0xffe9d9a4, 0xffdff6ef}},
        {"Scarlet",         "peak",  {0xfff0a35e, 0xffa3563f, 0xff7a3b46, 0xffffe2b0}},
        {"Sword",           "city",  {0xff9fc3e8, 0xff5b6fa8, 0xff3b4a7d, 0xfffff1bd}},
        {"Z-A",             "city",  {0xff2c2f55, 0xff5a4f94, 0xff3d3a70, 0xffffd98a}},
        {"Arceus",          "peak",  {0xffbcd7e6, 0xff6f8fa8, 0xff4f6d86, 0xffffffff}},
        {"Brilliant",       "cave",  {0xff46507c, 0xff2d3355, 0xff8fd0ee, 0xfff1fbff}},
        {"Diamond",         "cave",  {0xff46507c, 0xff2d3355, 0xff8fd0ee, 0xfff1fbff}},
        {"Platinum",        "cave",  {0xff5a6078, 0xff3a3f52, 0xffc8ccd8, 0xfff6f8ff}},
        {"HeartGold",       "sea",   {0xfff2c879, 0xffb77b3a, 0xff6f4a2a, 0xfffff0c4}},
        {"Black",           "city",  {0xff4a4d58, 0xff2c2e36, 0xff17181d, 0xfff2f2f2}},
        {"Showdown",        "duel",  {0xffd9e2ef, 0xffa8b7cf, 0xff6f7fa1, 0xffe8a15b}},
        {"Champions",       "duel",  {0xffe9d7a8, 0xffc49a4c, 0xff7b5a2c, 0xff4c8dff}},
        {"Let's Go",        "wood",  {0xffffe08a, 0xffa6cf6e, 0xff57964c, 0xfffff7d6}},
        {"Arknights",       "city",  {0xffc9cdd4, 0xff7d8492, 0xff4a505c, 0xfff0b45c}},
        {"Ultra",           "sea",   {0xffffb27a, 0xffd8735c, 0xff5d3f6b, 0xffffe6b8}},
        {"X and Y",         "photo", {0xffb8d7f2, 0xff86b9dd, 0xff5b7fc4, 0xffffffff}},
        {"Omega",           "sea",   {0xfff29a7c, 0xffb0503f, 0xff5b2f3a, 0xffffe3c9}},
        {"Animal Crossing", "sea",   {0xffa5e0d0, 0xff58b7ae, 0xff6fae5d, 0xfffdf6d8}},
        {"Splatoon",        "ink",   {0xff2b2440, 0xffe8569b, 0xff6adf6f, 0xffffffff}},
        {"Crystal",         "cave",  {0xffd2b25c, 0xff8e6f35, 0xfff7e7ae, 0xff5b4520}},
        {"Yellow",          "wood",  {0xfff7dc6a, 0xffd2a83c, 0xff8a6a28, 0xfffff6cf}},
        {"Monster Hunter",  "peak",  {0xffe6b7a1, 0xff94655f, 0xff5e4350, 0xfffff0e2}},
        {"Colosseum",       "duel",  {0xff6a5a8c, 0xff4a3e69, 0xff352c4e, 0xffc9b4ff}},
        {"Zelda",           "peak",  {0xfff5dfa2, 0xff7ba66a, 0xff4b7b57, 0xfffffbe6}},
        {"Azur",            "sea",   {0xffaecdf2, 0xff5583c4, 0xff33507f, 0xffffffff}},
        {"Fate",            "cards", {0xff24304f, 0xffd9c48a, 0xff8a6fb0, 0xfff4ead0}},
        {"Balatro",         "cards", {0xff2f6b52, 0xfff2efe4, 0xffc9d4cd, 0xffd9544c}},
        {"Suika",           "fruit", {0xfffbe6bf, 0xffe2574c, 0xff8bbf4c, 0xfff0a23c}},
        {"Forza",           "road",  {0xfff29d6b, 0xff5d3f6b, 0xff3a3350, 0xffffe3a6}},
        {"Mario Kart",      "road",  {0xff8fd0ee, 0xff7bc47f, 0xff6b7285, 0xffffffff}},
        {"Home",            "space", {0xff274b7a, 0xff7fc4ee, 0xffc8ecff, 0xffffffff}},
        {"Paper Mario",     "photo", {0xfff3d9b8, 0xffd9a06b, 0xffc4564a, 0xfffff7ea}},
        {"Mega Man",        "space", {0xff12305c, 0xff2f8fd6, 0xff7fe0ff, 0xffd6f7ff}},
        {"Dragon Quest",    "duel",  {0xffc8e3b0, 0xff8fb974, 0xff5f8a4e, 0xfff2d27a}},
        {"Inazuma",         "road",  {0xff8fd0ee, 0xffe9f3f7, 0xff5fae5a, 0xffffffff}},
        {"Pokopia",         "wood",  {0xfff7c9d8, 0xffa5d6a0, 0xff6fae5d, 0xffffffff}},
        {" GO",             "map",   {0xff9fdc9a, 0xff8fd0ee, 0xfff5f3e2, 0xff4c8dff}},
        {"Switch",          "photo", {0xff3a4152, 0xff566078, 0xffe5484d, 0xfff1f2f4}},
    };
    for (const GameArt& art : TABLE){
        if (game.contains(QString::fromUtf8(art.word), Qt::CaseInsensitive)){
            return art;
        }
    }
    //  One that is not in the list: always the same picture for the same name.
    static const GameArt OTHER[] = {
        {"", "space", {0xff1d2a45, 0xff4c8dff, 0xffa9c8ff, 0xffeaf1ff}},
        {"", "sea",   {0xff9ac7d9, 0xff4a86a8, 0xff2c5470, 0xffeef8fb}},
        {"", "peak",  {0xffd7c7e8, 0xff8b74ad, 0xff574372, 0xfffbf5ff}},
        {"", "city",  {0xff9fb4c9, 0xff5f7690, 0xff3b4c62, 0xffffe7b0}},
        {"", "wood",  {0xffbfe0c2, 0xff7fb58a, 0xff3f7a58, 0xfff6ffee}},
    };
    uint sum = 0;
    for (QChar letter : game){
        sum = sum * 31 + letter.unicode();
    }
    return OTHER[sum % 5];
}
class ArtBoard{
public:
    ArtBoard(const GameArt& art, int seed)
        : m_image(64, 40, QImage::Format_RGB32)
        , m_painter(&m_image)
        , m_seed(seed)
        , a(art.colors[0]), b(art.colors[1]), d(art.colors[2]), e(art.colors[3])
    {
        m_image.fill(a);
        paint(QString::fromLatin1(art.kind));
        m_painter.end();
    }
    const QImage& image() const{
        return m_image;
    }

private:
    static double hash(int x, int y, int s = 7){
        uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2147483647u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (double)(h ^ (h >> 16)) / 4294967296.0;
    }
    void px(double x, double y, double w, double h, const QColor& color){
        m_painter.fillRect(QRectF(std::round(x), std::round(y), std::max(1.0, std::round(w)), std::max(1.0, std::round(h))), color);
    }
    void ell(double cx, double cy, double rx, double ry, const QColor& color){
        cx = std::round(cx);
        cy = std::round(cy);
        for (int y = (int)-ry; y <= (int)ry; y++){
            const double w = std::floor(rx * std::sqrt(std::max(0.0, 1.0 - (y * y) / ((ry + 0.4) * (ry + 0.4)))));
            px(cx - w, cy + y, 2 * w + 1, 1, color);
        }
    }
    void hills(double y, double amp, const QColor& color){
        for (int x = 0; x < W; x++){
            const double h = y + std::round(std::sin(x * 0.13 + m_seed) * amp + std::sin(x * 0.05 + m_seed * 2) * amp);
            px(x, h, 1, H - h, color);
        }
    }
    void paint(const QString& kind){
        const int s = m_seed;
        if (kind == "wood"){
            ell(52, 9, 5, 5, e);
            hills(20, 2, b);
            for (int i = 0; i < 9; i++){
                const int h = 9 + (int)(hash(i, s) * 8);
                for (int j = 0; j < h; j++){
                    px(3 + i * 8 - j * 0.4, 34 - h + j, j * 0.8, 1, d);
                }
            }
            px(0, 34, W, 6, d);
        }else if (kind == "sea"){
            ell(48, 10, 6, 6, e);
            hills(24, 1, b);
            for (int i = 0; i < 12; i++){
                px(hash(i, s) * W, 27 + hash(i, 9) * 12, 6, 1, e);
            }
            ell(16, 25, 11, 4, d);
            px(14, 14, 2, 9, d);
            ell(15, 13, 6, 2, d);
        }else if (kind == "peak"){
            for (int i = 0; i < 3; i++){
                const int h = 18 + (int)(hash(i, s) * 10);
                for (int j = 0; j < h; j++){
                    px(12 + i * 20 - j * 0.8, 36 - h + j, j * 1.6, 1, j < 5 ? e : (i % 2 ? b : d));
                }
            }
            px(0, 35, W, 5, d);
        }else if (kind == "city"){
            ell(14, 9, 4, 4, e);
            for (int i = 0; i < 9; i++){
                const double h = 9 + hash(i, s) * 20;
                px(i * 8, 40 - h, 7, h, i % 2 ? b : d);
                for (int j = 0; j < h / 4 - 1; j++){
                    for (int k = 0; k < 2; k++){
                        if (hash(i * 9 + k, j, s) < 0.6){
                            px(i * 8 + 1 + k * 3, 42 - h + j * 4, 2, 2, e);
                        }
                    }
                }
            }
        }else if (kind == "cave"){
            for (int i = 0; i < 14; i++){
                const double h = 4 + hash(i, s) * 13;
                px(i * 5, 0, 5, h, b);
                px(i * 5, 40 - h * 0.7, 5, h, b);
            }
            ell(40, 22, 5, 7, d);
            ell(40, 20, 3, 4, e);
            ell(20, 26, 3, 4, d);
        }else if (kind == "space"){
            for (int i = 0; i < 26; i++){
                px(hash(i, s) * W, hash(i, 4) * H, 1, 1, e);
            }
            ell(42, 18, 10, 10, b);
            ell(39, 15, 5, 4, d);
            px(25, 19, 34, 1, e);
        }else if (kind == "road"){
            ell(32, 16, 7, 7, e);
            hills(20, 1, b);
            px(0, 24, W, 16, d);
            for (int j = 0; j < 16; j++){
                px(32 - j * 1.6 - 1, 24 + j, j * 3.2 + 3, 1, b);
                if (j % 5 < 3){
                    px(32 - j * 0.1, 24 + j, 1 + j * 0.2, 1, e);
                }
            }
        }else if (kind == "cards"){
            for (int i = 0; i < 4; i++){
                const double x = 7 + i * 13;
                const double y = 11 + std::abs(i - 1.5) * 2;
                px(x, y, 11, 18, i == 1 ? e : b);
                px(x + 2, y + 2, 7, 14, i == 1 ? b : d);
                ell(x + 5, y + 9, 2, 3, i == 1 ? a : e);
            }
        }else if (kind == "ink"){
            for (int i = 0; i < 9; i++){
                const double x = hash(i, s) * W;
                const double y = hash(i, 6) * H;
                const double r = 2 + std::floor(hash(i, 8) * 7);
                ell(x, y, r, r, i % 2 ? b : d);
                px(x, y, 2, r + 5, i % 2 ? b : d);
            }
        }else if (kind == "fruit"){
            const QColor three[3] = {b, d, e};
            for (int i = 0; i < 13; i++){
                const double r = 3 + std::floor(hash(i, s) * 5);
                ell(5 + (i % 7) * 9, 34 - (i / 7) * 11, r, r, three[i % 3]);
                px(4 + (i % 7) * 9, 31 - (i / 7) * 11, 2, 1, Qt::white);
            }
        }else if (kind == "duel"){
            px(0, 24, W, 16, b);
            ell(46, 24, 12, 3, d);
            ell(16, 34, 15, 4, d);
            ell(46, 15, 6, 7, e);
            ell(16, 25, 8, 8, d);
            ell(16, 23, 6, 6, e);
        }else if (kind == "map"){
            px(0, 0, W, 14, b);
            for (int i = 0; i < 5; i++){
                px(0, 17 + i * 5, W, 1, d);
            }
            for (int j = 0; j < 26; j++){
                px(32 - j * 0.7, 14 + j, 2 + j * 1.4, 1, d);
            }
            ell(14, 20, 4, 4, e);
            px(13, 24, 2, 7, e);
            ell(50, 18, 3, 3, e);
            px(49, 21, 2, 5, e);
        }else{
            hills(26, 2, b);
            px(14, 8, 36, 1, e);
            px(14, 30, 36, 1, e);
            px(14, 8, 1, 23, e);
            px(49, 8, 1, 23, e);
            ell(32, 21, 7, 6, d);
            px(29, 19, 2, 2, e);
            px(34, 19, 2, 2, e);
        }
    }

    static constexpr int W = 64;
    static constexpr int H = 40;
    QImage m_image;
    QPainter m_painter;
    int m_seed;
    QColor a, b, d, e;
};
const QPixmap& game_picture(const QString& game){
    static std::map<QString, QPixmap> made;
    const auto found = made.find(game);
    if (found != made.end()){
        return found->second;
    }
    int seed = 1;
    for (QChar letter : game){
        seed = (seed * 7 + letter.unicode()) % 29;
    }
    //  Four times as large with hard dots, then drawn smoothly at any size.
    const ArtBoard board(game_art(game), seed + 1);
    return made[game] = QPixmap::fromImage(board.image().scaled(64 * 8, 40 * 8, Qt::IgnoreAspectRatio, Qt::FastTransformation));
}


//  ---------------------------------------------------------------------
//  Drawing a room
//  ---------------------------------------------------------------------

enum class Press{ BLUE, PLAIN, AI, RED, GREEN, EMPTY };

class Kit{
public:
    Kit(Canvas& canvas, QPainter& painter_of, double x = SIDE_W)
        : s(skin())
        , p(painter_of)
        , m_canvas(canvas)
        , m_x(x)
    {
        p.save();
        p.scale(KIT, KIT);
        p.translate(x, 0);
    }
    ~Kit(){
        p.restore();
    }
    Kit(const Kit&) = delete;
    void operator=(const Kit&) = delete;

    //  A place of the room on the Canvas.
    static QRectF on_canvas(const QRectF& r, double x = SIDE_W){
        return QRectF((r.left() + x) * KIT, r.top() * KIT, r.width() * KIT, r.height() * KIT);
    }
    bool hit(const QString& id, const QRectF& r, bool enabled = true, bool tab = true){
        m_canvas.add_hit(id, on_canvas(r, m_x), enabled, tab);
        return enabled && m_canvas.hovered(id);
    }
    void focus(const QString& id, const QRectF& r, double radius){
        if (m_canvas.focused(id)){
            box(r.adjusted(-4, -4, 4, 4), radius + 4, QColor(), YELLOW, 2.2);
        }
    }

    void box(const QRectF& r, double radius, const QColor& fill, const QColor& ring = QColor(), double width = 1.4){
        panel(p, r, radius, fill, ring, width);
    }
    void icon(const QString& name, double cx, double cy, double size, const QColor& color, double width = 2.0, bool fill = false){
        draw_icon(p, name, QPointF(cx, cy), size, color, width, fill);
    }
    //  A line of text around "cy"; cut with an ellipsis at "room" when that is given.
    double text(
        const QString& words, double x, double cy, double px, int weight, const QColor& color,
        Qt::Alignment align = Qt::AlignLeft, double room = 0
    ){
        const QFont font = ui_font(px, weight);
        const QString shown = room > 0 ? QFontMetricsF(font).elidedText(words, Qt::ElideRight, room) : words;
        draw_text_cy(p, shown, x, cy + px * 0.03, font, color, align);
        return text_width(font, shown);
    }
    //  The size at which the words fit in "room": "px", or down to three quarters of it.
    static double fitted(const QString& words, double px, int weight, double room){
        const double w = text_width(ui_font(px, weight), words);
        return w <= room ? px : std::max(px * 0.75, px * room / w - 0.1);
    }
    static QFont pixel_font(double px){
        QFont font = display_font((int)std::lround(px));
        font.setHintingPreference(QFont::PreferNoHinting);
        return font;
    }
    //  A heading, in the letters of the pixel games.
    double head(const QString& words, double x, double cy, double px, const QColor& color, double room = 0, Qt::Alignment align = Qt::AlignLeft){
        const QFont font = pixel_font(px);
        const QString shown = room > 0 ? QFontMetricsF(font).elidedText(words, Qt::ElideRight, room) : words;
        draw_text_cy(p, shown, x, cy, font, color, align);
        return text_width(font, shown);
    }
    double title(const QString& words, double room = 0){
        return head(words, 36, 55, 56, s.tx, room);
    }
    //  More lines; returns where the next thing can go.
    double para(const QString& words, double x, double y, double room, double px, const QColor& color, double pitch, int most = 99, int weight = 500){
        const QFont font = ui_font(px, weight);
        QStringList lines = wrap_text(font, words, room);
        if (lines.size() > most){
            lines = lines.mid(0, most);
            lines.back() = QFontMetricsF(font).elidedText(lines.back() + " " + QString(QChar(0x2026)), Qt::ElideRight, room);
            if (!lines.back().endsWith(QChar(0x2026))){
                lines.back() += QChar(0x2026);
            }
        }
        for (const QString& line : lines){
            draw_text_cy(p, line, x, y + pitch / 2.0, font, color);
            y += pitch;
        }
        return y;
    }
    //  A small round mark, in the colors that are set.
    void dot(const QPointF& center, double radius){
        p.drawEllipse(center, radius, radius);
        if (g_ink != nullptr){
            g_ink->add(p, QRectF(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius), 1.0, QString(QChar(0x25cf)));
        }
    }
    double lamp(double x, double cy, const QColor& color, const QString& words, double px = 16){
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        dot(QPointF(x + 5, cy), 5);
        return 17 + text(words, x + 17, cy, px, 500, s.mut);
    }
    static double lamp_w(const QString& words, double px = 16){
        return 17 + text_width(ui_font(px, 500), words);
    }
    static double button_w(const QString& words, bool with_icon = false, double px = 18){
        return text_width(ui_font(px, 600), words) + 40 + (with_icon ? 28 : 0);
    }
    void button(const QString& id, const QString& words, const QRectF& r, Press kind = Press::PLAIN, const QString& icon_name = QString(), bool enabled = true, double px = 18){
        const bool over = hit(id, r, enabled);
        QColor fill;
        QColor ink;
        switch (kind){
        case Press::BLUE:
            fill = NEW_BLUE;
            ink = NEW_ON_BLUE;
            break;
        case Press::AI:
            fill = NEW_AI;
            ink = QColor(0x2b, 0x12, 0x07);
            break;
        case Press::RED:
            fill = NEW_LIVE;
            ink = Qt::white;
            break;
        case Press::GREEN:
            fill = NEW_OK;
            ink = QColor(0x06, 0x26, 0x15);
            break;
        case Press::EMPTY:
            fill = over ? s.ctl : QColor();
            ink = s.tx;
            break;
        default:
            fill = s.ctl;
            ink = s.tx;
            break;
        }
        if (over && fill.isValid()){
            fill = s.dark || kind != Press::PLAIN ? fill.lighter(112) : fill.darker(106);
        }
        const double old = p.opacity();
        if (!enabled){
            p.setOpacity(old * 0.45);
        }
        const double radius = std::min(14.0, r.height() / 2.0);
        box(r, radius, fill, kind == Press::EMPTY ? s.line : QColor());
        const double words_w = std::min(text_width(ui_font(px, 600), words), r.width() - 16 - (icon_name.isEmpty() ? 0 : 28));
        double x = r.center().x() - words_w / 2.0;
        if (!icon_name.isEmpty()){
            const double total = words.isEmpty() ? 20 : words_w + 28;
            x = r.center().x() - total / 2.0;
            icon(icon_name, x + 10, r.center().y(), 20, ink, 2.2);
            x += 28;
        }
        if (!words.isEmpty()){
            text(words, x, r.center().y(), px, 600, ink, Qt::AlignLeft, words_w + 1);
        }
        p.setOpacity(old);
        focus(id, r, radius);
    }
    //  Its width by the words in it.
    double button_at(const QString& id, const QString& words, double x, double y, double h = 44, Press kind = Press::PLAIN, const QString& icon_name = QString(), bool enabled = true){
        const double w = button_w(words, !icon_name.isEmpty());
        button(id, words, QRectF(x, y, w, h), kind, icon_name, enabled);
        return w;
    }
    void toggle(const QString& id, double x, double cy, bool on, bool enabled = true){
        const QRectF r(x, cy - 14, 52, 28);
        const bool over = hit(id, r.adjusted(-6, -8, 6, 8), enabled);
        box(r, 14, on ? NEW_BLUE : s.ctl, over ? s.mut : QColor());
        p.setPen(Qt::NoPen);
        p.setBrush(on ? QColor(Qt::white) : s.mut);
        p.drawEllipse(QPointF(on ? r.right() - 14 : r.left() + 14, cy), 10, 10);
        focus(id, r, 14);
    }
    //  Two or more words of which one is on; returns where it ends.
    double segment(const std::vector<std::pair<QString, QString>>& choices, const QString& on, double x, double y, double h = 42){
        double total = 8;
        for (const auto& choice : choices){
            total += text_width(ui_font(17, 600), choice.second) + 40;
        }
        box(QRectF(x, y, total, h), 12, s.panel);
        double at = x + 4;
        for (const auto& choice : choices){
            const double w = text_width(ui_font(17, 600), choice.second) + 40;
            const QRectF r(at, y + 4, w, h - 8);
            const bool over = hit(choice.first, r);
            const bool chosen = choice.first == on;
            if (chosen || over){
                box(r, 9, chosen ? s.ctl : with_alpha(s.ctl, 0.45));
            }
            text(choice.second, r.center().x(), r.center().y(), 17, 600, chosen ? s.tx : s.mut, Qt::AlignHCenter);
            focus(choice.first, r, 9);
            at += w;
        }
        return x + total;
    }
    //  A picture that fills "r" (what does not fit is cut off), with round corners.
    void picture(const QPixmap& image, const QRectF& r, double radius, double alpha = 1.0){
        if (image.isNull()){
            return;
        }
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(r, radius, radius);
        p.setClipPath(clip, Qt::IntersectClip);
        const double scale = std::max(r.width() / image.width(), r.height() / image.height());
        const double w = r.width() / scale;
        const double h = r.height() / scale;
        const double old = p.opacity();
        p.setOpacity(old * alpha);
        p.drawPixmap(r, image, QRectF((image.width() - w) / 2.0, (image.height() - h) / 2.0, w, h));
        p.setOpacity(old);
        p.restore();
    }
    void live_picture(const QImage& image, const QRectF& r, double radius){
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(r, radius, radius);
        p.setClipPath(clip, Qt::IntersectClip);
        p.fillRect(r, QColor(6, 6, 8));
        if (!image.isNull()){
            //  A phone stands up: all of it is shown.
            const bool upright = image.height() > image.width();
            const double sx = r.width() / image.width();
            const double sy = r.height() / image.height();
            const double scale = upright ? std::min(sx, sy) : std::max(sx, sy);
            const QSizeF size(image.width() * scale, image.height() * scale);
            p.drawImage(QRectF(r.center().x() - size.width() / 2, r.center().y() - size.height() / 2, size.width(), size.height()), image);
        }
        p.restore();
    }
    void bar(const QRectF& r, double part, const QColor& color){
        box(r, r.height() / 2, s.ctl);
        if (part > 0){
            box(QRectF(r.left(), r.top(), std::max(r.height(), r.width() * clamp01(part)), r.height()), r.height() / 2, color);
        }
    }
    //  A badge: gold with a tick when it is had, an open shape when it is not.
    void badge(const QPointF& center, double radius, bool got){
        QPolygonF hexagon;
        for (int k = 0; k < 6; k++){
            const double angle = 3.14159265 / 3 * k + 3.14159265 / 6;
            hexagon << center + QPointF(radius * std::cos(angle), radius * std::sin(angle));
        }
        p.setPen(QPen(got ? NEW_WARN : s.line, radius * 0.14, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(got ? NEW_WARN : s.panel);
        p.drawPolygon(hexagon);
        if (got){
            icon("ok", center.x(), center.y(), radius * 0.94, QColor(0x2b, 0x1e, 0x02), 3);
        }
    }
    void line(double x0, double y0, double x1, double y1, const QColor& color, double width = 1.4){
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x0, y0), QPointF(x1, y1));
    }

    const Skin& s;
    QPainter& p;

private:
    Canvas& m_canvas;
    double m_x;
};

//  What plays in a title "Pokémon FireRed and LeafGreen: Auto Story".
struct PlayTitle{
    QString game;
    QString program;
};
PlayTitle play_title(const QString& title){
    const qsizetype at = title.lastIndexOf(": ");
    PlayTitle out;
    if (at < 0){
        out.game = short_game_name(title);
        return out;
    }
    out.game = short_game_name(title.left(at));
    out.program = title.mid(at + 2);
    return out;
}
QString short_time(int64_t ms){
    const int64_t s = std::max<int64_t>(0, ms / 1000);
    if (s < 3600){
        return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
    }
    return QString("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}



//  ---------------------------------------------------------------------
//  What all rooms use
//  ---------------------------------------------------------------------

//  The picture of a console by its code (the setup's), as an icon.
QString machine_icon(const QString& code){
    static const std::map<QString, QString> ICONS{
        {"switch", "m-handheld"}, {"switch2", "m-dock"}, {"mobile", "m-phone"}, {"iphone", "m-phone"},
        {"ps3", "m-tower"}, {"psremote", "m-tower"}, {"psdirect", "m-tower"},
        {"xbox", "m-box"}, {"xbox360", "m-tower"}, {"xboxremote", "m-box"}, {"xboxdirect", "m-box"},
        {"gamecube", "m-cube"}, {"n64", "m-n64"}, {"ps1", "m-ps1"}, {"ps2", "m-ps2"}, {"dreamcast", "m-dream"},
        //  (Of an older version: an installation that was not opened since.)
        {"retro", "m-cube"}, {"psclassic", "m-retro"}, {"wiiu", "m-wiiu"}, {"steam", "m-deck"},
        {"vita", "m-vita"}, {"3ds", "m-clam"}, {"mgba", "m-gb"},
    };
    const auto it = ICONS.find(code);
    return it == ICONS.end() ? QString("m-handheld") : it->second;
}
//  A machine is drawn on a field of 64 x 58: "width" is how wide it gets.
void machine(Kit& kit, const QString& code, double cx, double cy, double width, const QColor& color){
    kit.icon(machine_icon(code), cx, cy, width, color, 2.4);
}

bool plays_now(const InstanceInfo& info){
    return info.running && !info.closing && info.state == "running";
}
QString play_text(const InstanceInfo& info, const char* key){
    return info.play.value(key).toString();
}
double play_number(const InstanceInfo& info, const char* key, double none = -1){
    const QJsonValue value = info.play.value(key);
    return value.isDouble() ? value.toDouble() : none;
}
qint64 played_ms(const InstanceInfo& info){
    const double since = play_number(info, "since", 0);
    return since <= 0 ? 0 : std::max<qint64>(0, QDateTime::currentMSecsSinceEpoch() - (qint64)since);
}
//  An error on one line: what is wrong in plain words, when it is known (AIPlaysAll_ErrorHelp.h).
QString error_in_words(const QString& error){
    const ErrorHelp help = error_help(error);
    return help.known ? help.title : error.simplified();
}
//  Its light: green plays, red stopped with an error, blue is open, grey is off.
QColor light_of(const InstanceInfo& info){
    if (!info.running || info.closing){
        return skin().dim;
    }
    const QString error = play_text(info, "error");
    if (!error.isEmpty()){
        return phone_waits_for_person(error) ? NEW_WARN : NEW_BAD;
    }
    return plays_now(info) ? NEW_OK : NEW_BLUE;
}
//  How far a story is, 0 to 1; -1: it is no story.
double story_part(const InstanceInfo& info){
    const double count = play_number(info, "parts", 0);
    const double number = play_number(info, "part", 0);
    return count < 1 || number < 1 ? -1 : clamp01((number - 1) / count);
}

//  An empty place with a dashed edge: "add one here".
void dashed_tile(Kit& kit, Canvas& canvas, const QString& id, const QRectF& r, const QString& icon, const QString& words, const QString& more){
    const bool over = kit.hit(id, r);
    kit.p.setPen(QPen(over || canvas.focused(id) ? NEW_BLUE : kit.s.line, 1.8, Qt::DashLine, Qt::RoundCap));
    kit.p.setBrush(over ? with_alpha(NEW_BLUE, 0.07) : QColor(0, 0, 0, 0));
    kit.p.drawRoundedRect(r, 18, 18);
    const double cy = r.center().y() - (more.isEmpty() ? 14 : 26);
    kit.icon(icon, r.center().x(), cy - 16, 30, over ? NEW_BLUE : kit.s.mut, 2.2);
    kit.text(words, r.center().x(), cy + 24, 18, 600, kit.s.tx, Qt::AlignHCenter, r.width() - 30);
    if (!more.isEmpty()){
        double y = cy + 44;
        const QFont font = ui_font(15, 500);
        for (const QString& line : wrap_text(font, more, r.width() - 48)){
            kit.text(line, r.center().x(), y + 10, 15, 500, kit.s.mut, Qt::AlignHCenter);
            y += 20;
        }
    }
}


//  A room: a page with the bar next to it.
class Room : public Page{
public:
    virtual bool is_room() const override{
        return true;
    }
    virtual bool shows_menu() const override{
        return false;
    }
    virtual void step(double dt) override{
        m_clock += dt;
    }
    virtual bool calm(double t) const override{
        return t > 0.6;
    }

protected:
    double m_clock = 0;
};


//  ---------------------------------------------------------------------
//  Now: all that plays
//  ---------------------------------------------------------------------

class NowRoom : public Room{
public:
    explicit NowRoom(Canvas& canvas){
        canvas.set_focus_id("arm:now");
    }
    virtual const char* name() const override{
        return "now";
    }
    virtual const char* arm() const override{
        return "now";
    }
    virtual double calm_interval() const override{
        return 0.1;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        const std::vector<InstanceInfo>& all = canvas.installations();
        std::vector<size_t> shown;
        size_t playing = 0;
        for (size_t c = 0; c < all.size(); c++){
            if (plays_now(all[c])){
                shown.push_back(c);
                playing++;
            }
        }
        for (size_t c = 0; c < all.size(); c++){
            if (!plays_now(all[c]) && all[c].running && !play_text(all[c], "error").isEmpty()){
                shown.push_back(c);
            }
        }
        if (shown.empty()){
            paint_quiet(canvas, kit, all);
            return;
        }
        const size_t wrong = shown.size() - playing;
        QString title = playing == 1 ? T("1 console plays") : T("%1 consoles play").arg((int)playing);
        if (wrong > 0){
            title += ", " + (wrong == 1 ? T("1 stopped") : T("%1 stopped").arg((int)wrong));
        }else{
            title += ", " + T("all is well");
        }
        kit.title(title, 1240);

        //  This console first, else the one that was picked.
        size_t big = 0;
        for (size_t c = 0; c < shown.size(); c++){
            if (all[shown[c]].id == canvas.own_id()){
                big = c;
            }
        }
        for (size_t c = 0; c < shown.size(); c++){
            if (all[shown[c]].id == m_big){
                big = c;
            }
        }
        const size_t first = shown[big];
        shown.erase(shown.begin() + (std::ptrdiff_t)big);
        paint_big(canvas, kit, all[first], canvas.installation_picture(first), QRectF(36, 100, 828, 690));

        const size_t beside = std::min<size_t>(4, std::max<size_t>(2, shown.size()));
        const double gap = 18;
        const double h = (690 - gap * (double)(beside - 1)) / (double)beside;
        for (size_t c = 0; c < beside; c++){
            const QRectF r(884, 100 + (double)c * (h + gap), 412, h);
            if (c < shown.size()){
                paint_small(canvas, kit, all[shown[c]], canvas.installation_picture(shown[c]), r);
            }else if (c == shown.size()){
                dashed_tile(kit, canvas, "now-more", r, "plus", T("Let another console play"), T("Each console plays its own game, next to this one."));
            }
        }
        paint_today(kit);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("now:")){
            canvas.open_console(id.mid(4), "stage");
        }else if (id.startsWith("now-big:")){
            m_big = id.mid(8);
        }else if (id.startsWith("now-stop:")){
            canvas.stop_console(id.mid(9));
        }else if (id.startsWith("now-go:")){
            const QString where = id.mid(7);
            if (where == canvas.own_id() && !canvas.resume_program().isEmpty()){
                canvas.go_on();
            }else{
                canvas.open_console(where, "go-on");
            }
        }else if (id.startsWith("now-open:")){
            canvas.open_console(id.mid(9), "games");
        }else if (id == "now-more" || id == "now-devices"){
            canvas.go_room("devices");
        }else if (id == "now-games"){
            canvas.go_room("games");
        }else if (id == "now-runs"){
            canvas.go_room("runs");
        }
    }
    //  A double-click on a picture is the same as a click: it opens it.
    virtual void enter_pressed(Canvas& canvas) override{
        canvas.go_room("games");
    }

private:
    //  How long what plays there still takes: "~45 min left". Empty: not known.
    static QString time_left(const InstanceInfo& info){
        return TimeLeft::short_line(TimeLeft::estimate_from_json(info.play.value("left").toObject()));
    }

    void paint_big(Canvas& canvas, Kit& kit, const InstanceInfo& info, const QPixmap& picture, const QRectF& r){
        const Skin& s = kit.s;
        const bool own = info.id == canvas.own_id();
        const QString id = "now:" + info.id;
        const QRectF screen(r.left() + 12, r.top() + 12, r.width() - 24, 452);
        const bool over = kit.hit(id, QRectF(r.left(), r.top(), r.width(), 480));
        kit.box(r, 22, s.panel, over || canvas.focused(id) ? NEW_BLUE : QColor(), 2);
        const QImage live = own ? canvas.player_picture() : QImage();
        if (!live.isNull()){
            kit.live_picture(live, screen, 14);
        }else if (!picture.isNull()){
            kit.live_picture(picture.toImage(), screen, 14);
        }else{
            const PlayTitle play = play_title(info.title);
            kit.picture(game_picture(play.game), screen, 14, 0.55);
            kit.text(T("The picture comes in a moment"), screen.center().x(), screen.center().y(), 20, 500, Qt::white, Qt::AlignHCenter);
        }
        const PlayTitle play = play_title(info.title);
        const QString error = play_text(info, "error");
        if (!error.isEmpty() && !plays_now(info)){
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(QColor(0, 0, 0, 150));
            kit.p.drawRoundedRect(screen, 14, 14);
            //  (A phone that waits for its owner is no error.)
            const bool phone = phone_waits_for_person(error);
            kit.icon(phone ? "m-phone" : "warn", screen.center().x(), screen.center().y() - 40, 54, phone ? NEW_BLUE : NEW_BAD, 2);
            kit.text(phone ? T("Look at your phone") : T("Stopped with an error"), screen.center().x(), screen.center().y() + 14, 22, 600, Qt::white, Qt::AlignHCenter);
            kit.text(phone ? error.simplified() : error_in_words(error), screen.center().x(), screen.center().y() + 44, 16, 500, QColor(255, 255, 255, 200), Qt::AlignHCenter, screen.width() - 80);
        }

        double y = screen.bottom() + 34;
        const double x = r.left() + 26;
        const double button_x = r.right() - 20;
        double room = r.width() - 60;
        double stop_w = 0;
        if (plays_now(info)){
            const bool stops = canvas.console_stops(info);
            const QString stop = stops ? T("Stops...") : T("Stop");
            stop_w = Kit::button_w(stop, true) + 10;
            kit.button("now-stop:" + info.id, stop, QRectF(button_x - stop_w, y - 18, stop_w, 48), Press::RED, "stop", !stops && (!own || canvas.player_can_stop()));
            room -= stop_w + 14;
        }
        {
            const QString look = T("Watch");
            const double w = Kit::button_w(look, true);
            const double at = button_x - w - (stop_w > 0 ? stop_w + 12 : 0);
            kit.button("now:" + info.id, look, QRectF(at, y - 18, w, 48), Press::PLAIN, "big");
            room -= w + 14;
        }
        kit.head(play.program.isEmpty() ? play.game : play.program, x, y, 40, s.tx, room);
        y += 34;
        kit.text(play.program.isEmpty() ? instance_name_text(info) : play.game + "  ·  " + instance_name_text(info), x, y, 18, 500, s.mut, Qt::AlignLeft, room);
        y += 40;
        const double part = story_part(info);
        const QString doing = play_text(info, "doing");
        if (part >= 0){
            const QString words = play_text(info, "part_name");
            const QString where = T("Part %1 of %2").arg((int)play_number(info, "part")).arg((int)play_number(info, "parts"));
            kit.text(words.isEmpty() ? where : words, x, y, 18, 600, s.tx, Qt::AlignLeft, r.width() - 240);
            kit.text(where, r.right() - 26, y, 16, 500, s.mut, Qt::AlignRight);
            y += 22;
            kit.bar(QRectF(x, y, r.width() - 52, 10), part, NEW_BLUE);
            y += 28;
        }else{
            y += 6;
        }
        const QString left = plays_now(info) ? time_left(info) : QString();
        const double left_w = left.isEmpty() ? 0 : text_width(ui_font(16, 600), left) + 20;
        kit.text(left, r.right() - 26, y, 16, 600, s.tx, Qt::AlignRight);
        if (!doing.isEmpty()){
            kit.text(doing, x, y, 16, 500, s.mut, Qt::AlignLeft, r.width() - 52 - left_w);
        }
        //  The time, the picture, the sound, the board.
        y = r.bottom() - 26;
        const double right = r.right() - 26;
        double at = x;
        const auto lamp = [&](const QColor& color, const QString& words){
            if (at + Kit::lamp_w(words) <= right){
                at += kit.lamp(at, y, color, words) + 26;
            }
        };
        if (played_ms(info) > 0 && plays_now(info)){
            lamp(NEW_OK, T("Plays %1").arg(short_time(played_ms(info))));
        }
        const QString board = info.board_port;
        if (!board.isEmpty()){
            lamp(info.board_open ? NEW_OK : s.dim, T("Board %1").arg(board));
        }
        const double fps = play_number(info, "fps", 0);
        if (fps > 0){
            lamp(NEW_OK, T("Picture %1 a second").arg((int)std::lround(fps)));
        }
        //  The badges get what is left: closer together when there are many (Scarlet
        //  and Violet has 18), and as words when even that does not fit.
        const int badges = (int)play_number(info, "badges_total", 0);
        if (badges > 0){
            const int had = (int)play_number(info, "badges", 0);
            const double step = std::min(22.0, (right - at) / badges);
            const QString words = T("Badge %1 of %2").arg(had).arg(badges);
            if (step >= 11){
                for (int c = 0; c < badges; c++){
                    kit.p.setPen(QPen(c < had ? NEW_WARN : s.line, 1.6));
                    kit.p.setBrush(c < had ? NEW_WARN : s.ctl);
                    kit.dot(QPointF(right - step * (badges - c - 0.5), y), step * 7 / 22);
                }
            }else if (at + text_width(ui_font(16, 500), words) <= right){
                kit.text(words, right, y, 16, 500, s.mut, Qt::AlignRight);
            }
        }
    }

    void paint_small(Canvas& canvas, Kit& kit, const InstanceInfo& info, const QPixmap& picture, const QRectF& r){
        const Skin& s = kit.s;
        const QString id = "now:" + info.id;
        const bool over = kit.hit(id, r);
        kit.box(r, 18, s.panel, over || canvas.focused(id) ? NEW_BLUE : QColor(), 2);
        const PlayTitle play = play_title(info.title);
        const double foot = 78;
        const QRectF screen(r.left() + 10, r.top() + 10, r.width() - 20, r.height() - foot - 10);
        if (!picture.isNull()){
            kit.live_picture(picture.toImage(), screen, 12);
        }else{
            kit.picture(game_picture(play.game), screen, 12, 0.7);
        }
        const QString error = play_text(info, "error");
        if (!error.isEmpty() && !plays_now(info)){
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(QColor(0, 0, 0, 150));
            kit.p.drawRoundedRect(screen, 12, 12);
            const bool phone = phone_waits_for_person(error);
            kit.icon(phone ? "m-phone" : "warn", screen.center().x(), screen.center().y(), 40, phone ? NEW_BLUE : NEW_BAD, 2);
        }
        if (plays_now(info)){
            kit.button("now-stop:" + info.id, QString(), QRectF(screen.right() - 48, screen.top() + 8, 40, 40), Press::RED, "stop", !canvas.console_stops(info));
        }
        const double x = r.left() + 20;
        double y = r.bottom() - foot + 24;
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(light_of(info));
        kit.p.drawEllipse(QPointF(x + 5, y), 5, 5);
        const QString time = plays_now(info) && played_ms(info) > 0 ? short_time(played_ms(info)) : QString();
        kit.text(play.program.isEmpty() ? instance_state_text(info) : play.program, x + 18, y, 19, 600, s.tx, Qt::AlignLeft, r.width() - 130);
        kit.text(time, r.right() - 20, y, 16, 500, s.mut, Qt::AlignRight);
        y += 26;
        const QString left = plays_now(info) ? time_left(info) : QString();
        const double left_w = left.isEmpty() ? 0 : text_width(ui_font(15, 500), left) + 14;
        kit.text(left, r.right() - 20, y, 15, 500, s.mut, Qt::AlignRight);
        kit.text(play.game.isEmpty() ? instance_name_text(info) : play.game + "  ·  " + instance_name_text(info), x + 18, y, 15, 500, s.mut, Qt::AlignLeft, r.width() - 60 - left_w);
        const double part = story_part(info);
        if (part >= 0){
            kit.bar(QRectF(x, r.bottom() - 12, r.width() - 40, 5), part, NEW_BLUE);
        }
    }

    //  What today brought, of all consoles together.
    void paint_today(Kit& kit){
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_today_at > 20000){
            m_today_at = now;
            const std::vector<RunStats::Run> runs = RunStats::read_runs(RunStats::runs_path());
            const qint64 midnight = QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();
            m_today = RunStats::totals(runs, midnight);
        }
        const QRectF r(36, 806, 1260, 64);
        kit.box(r, 16, kit.s.panel);
        double x = r.left() + 24;
        const double cy = r.center().y();
        x += kit.text(T("Today"), x, cy, 18, 600, kit.s.tx) + 34;
        auto number = [&](const QString& value, const QString& words){
            x += kit.head(value, x, cy - 1, 30, kit.s.tx) + 9;
            x += kit.text(words, x, cy, 16, 500, kit.s.mut) + 34;
        };
        number(QString::number(m_today.runs), m_today.runs == 1 ? T("run done") : T("runs done"));
        number(RunStats::duration_text(m_today.ran_ms), T("played"));
        if (m_today.badges > 0){
            number(QString::number(m_today.badges), m_today.badges == 1 ? T("badge") : T("badges"));
        }
        if (m_today.shinies > 0){
            number(QString::number(m_today.shinies), m_today.shinies == 1 ? T("shiny") : T("shinies"));
        }
        const QString more = T("All runs");
        const double w = Kit::button_w(more);
        kit.button("now-runs", more, QRectF(r.right() - w - 10, r.top() + 10, w, 44), Press::PLAIN, QString(), true, 17);
    }

    //  Nothing plays: each console with what it can go on with.
    void paint_quiet(Canvas& canvas, Kit& kit, const std::vector<InstanceInfo>& all){
        const Skin& s = kit.s;
        kit.title(T("Nothing plays now"), 900);
        kit.text(T("Go on where you were, or pick a game."), 36, 100, 19, 500, s.mut);
        const double w = Kit::button_w(T("Pick a game"), true) + 8;
        kit.button("now-games", T("Pick a game"), QRectF(1296 - w, 32, w, 50), Press::BLUE, "play");
        const size_t count = std::min<size_t>(all.size(), 5);
        const double width = 408;
        const double height = 340;
        size_t place = 0;
        for (size_t c = 0; c < count; c++, place++){
            const InstanceInfo& info = all[c];
            const QRectF r(36 + (double)(place % 3) * (width + 18), 136 + (double)(place / 3) * (height + 18), width, height);
            const bool own = info.id == canvas.own_id();
            const QString game = own ? canvas.resume_game() : play_text(info, "resume_game");
            const QString program = own ? canvas.resume_program() : play_text(info, "resume_program");
            kit.box(r, 20, s.panel);
            const QRectF screen(r.left() + 10, r.top() + 10, r.width() - 20, 196);
            const QPixmap& picture = canvas.installation_picture(c);
            if (!game.isEmpty()){
                kit.picture(game_picture(game), screen, 13, info.running ? 1.0 : 0.6);
            }else if (!picture.isNull()){
                kit.live_picture(picture.toImage(), screen, 13);
            }else{
                kit.box(screen, 13, s.ctl);
                machine(kit, play_text(info, "console"), screen.center().x(), screen.center().y(), 96, s.mut);
            }
            const double x = r.left() + 22;
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(light_of(info));
            kit.p.drawEllipse(QPointF(x + 5, screen.bottom() + 26), 5, 5);
            kit.text(instance_name_text(info), x + 18, screen.bottom() + 26, 19, 600, s.tx, Qt::AlignLeft, r.width() - 60);
            kit.text(
                program.isEmpty() ? instance_state_text(info) : program + "  ·  " + short_game_name(game),
                x, screen.bottom() + 52, 16, 500, s.mut, Qt::AlignLeft, r.width() - 44
            );
            const double by = r.bottom() - 58;
            if (!program.isEmpty()){
                const QString words = T("Continue");
                const double bw = Kit::button_w(words, true);
                kit.button("now-go:" + info.id, words, QRectF(x - 6, by, bw, 46), Press::BLUE, "play");
                kit.button("now-open:" + info.id, T("Another game"), QRectF(x + bw + 4, by, Kit::button_w(T("Another game")), 46), Press::PLAIN);
            }else{
                const QString words = info.running ? T("Pick a game") : T("Turn on");
                kit.button("now-open:" + info.id, words, QRectF(x - 6, by, Kit::button_w(words, true), 46), Press::PLAIN, info.running ? "play" : "plus", !info.starting && !info.closing);
            }
        }
        const QRectF r(36 + (double)(place % 3) * (width + 18), 136 + (double)(place / 3) * (height + 18), width, height);
        dashed_tile(kit, canvas, "now-devices", r, "plus", T("Another console"), T("Plug it in and AIPlaysAll shows you the steps."));
    }

    QString m_big;
    qint64 m_today_at = 0;
    RunStats::Totals m_today;
};


//  ---------------------------------------------------------------------
//  Games
//  ---------------------------------------------------------------------

class GamesRoom : public Room{
public:
    GamesRoom(Canvas& canvas, int selected)
        : m_canvas(&canvas)
    {
        const SetupRequest& request = canvas.request();
        const QString console = console_shown(canvas);
        for (int c = 0; c < (int)request.games.size(); c++){
            if (request.games[(size_t)c].enabled && game_is_for_console(request.games[(size_t)c], console)){
                m_order.push_back(c);
            }
        }
        canvas.set_focus_id(selected >= 0 ? "game:" + QString::number(selected) : m_order.empty() ? QString("console") : "game:" + QString::number(m_order.front()));
    }
    virtual const char* name() const override{
        return "games";
    }
    virtual const char* arm() const override{
        return "games";
    }
    virtual void step(double dt) override{
        Room::step(dt);
        m_scroll.step(dt, 16.0);
    }
    virtual bool calm(double t) const override{
        return t > 0.6 && m_scroll.value == m_scroll.target;
    }
    virtual QString state() const override{
        return "query=" + m_query + ";games=" + QString::number(m_order.size());
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        const Skin& s = kit.s;
        const QString console = console_shown(canvas);
        const double title_w = kit.title(T("Games"), 500);
        {
            const QString words = T("For %1").arg(console_display_name(console));
            const double w = text_width(ui_font(16, 600), words) + 62;
            const QRectF r(36 + title_w + 24, 38, std::min(w, 700 - title_w), 38);
            const bool over = kit.hit("console", r);
            kit.box(r, 19, over ? s.ctl : s.panel);
            kit.text(words, r.left() + 18, r.center().y(), 16, 600, s.mut, Qt::AlignLeft, r.width() - 56);
            kit.icon("swap", r.right() - 22, r.center().y(), 16, over ? NEW_BLUE : s.mut, 2.2);
            kit.focus("console", r, 19);
            //  Which Pokemon the player has, over all games.
            const QString pokemon = T("Collection");
            const QRectF all(r.right() + 12, 38, text_width(ui_font(16, 600), pokemon) + 62, 38);
            const bool all_over = kit.hit("to-collection", all);
            kit.box(all, 19, all_over ? s.ctl : s.panel);
            kit.icon("ball", all.left() + 24, all.center().y(), 20, all_over ? NEW_BLUE : s.mut, 2);
            kit.text(pokemon, all.left() + 44, all.center().y(), 16, 600, s.mut);
            kit.focus("to-collection", all, 19);
        }
        paint_field(kit, canvas, QRectF(876, 30, 420, 52), m_query, T("Search on a game or what you want"), "gsearch", "gsearch-clear");

        const QRectF area(20, 100, 1300, 792);
        kit.p.save();
        kit.p.setClipRect(area, Qt::IntersectClip);
        if (m_query.isEmpty()){
            paint_all(canvas, kit, area);
        }else{
            paint_found(canvas, kit, area);
        }
        kit.p.restore();
    }

    static void paint_field(Kit& kit, Canvas& canvas, const QRectF& r, const QString& query, const QString& hint, const QString& id, const QString& clear){
        const Skin& s = kit.s;
        const bool over = kit.hit(id, r);
        kit.box(r, r.height() / 2, s.panel, !query.isEmpty() ? NEW_BLUE : over || canvas.focused(id) ? s.mut : s.line, 1.6);
        kit.icon("search", r.left() + 26, r.center().y(), 20, s.mut, 2.2);
        if (query.isEmpty()){
            kit.text(hint, r.left() + 50, r.center().y(), 17, 500, s.dim, Qt::AlignLeft, r.width() - 70);
            return;
        }
        const double w = kit.text(query, r.left() + 50, r.center().y(), 18, 600, s.tx, Qt::AlignLeft, r.width() - 110);
        kit.line(r.left() + 53 + w, r.center().y() - 11, r.left() + 53 + w, r.center().y() + 11, NEW_BLUE, 2);
        const QRectF x(r.right() - 46, r.center().y() - 18, 36, 36);
        const bool hot = kit.hit(clear, x, true, false);
        kit.icon("close", x.center().x(), x.center().y(), 16, hot ? s.tx : s.mut, 2.4);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "console"){
            canvas.go_console_again(-1);
        }else if (id == "to-collection"){
            canvas.go_room("collection");
        }else if (id == "gsearch-clear"){
            set_query(QString());
        }else if (id == "resume"){
            canvas.go_on();
        }else if (id == "resume-open"){
            canvas.go_resume_page();
        }else if (id.startsWith("game:")){
            canvas.go_programs(id.mid(5).toInt());
        }else if (id.startsWith("found:")){
            const size_t index = (size_t)id.mid(6).toInt();
            const std::vector<HomeProgram>& programs = canvas.request().programs;
            if (index < programs.size()){
                canvas.pick_program(programs[index].game, programs[index].name);
            }
        }
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        const int key = event.key();
        if (key == Qt::Key_Backspace && !m_query.isEmpty()){
            set_query(m_query.left(m_query.size() - 1));
            return true;
        }
        if (key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down){
            return move(canvas, key);
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Backtab){
            return false;
        }
        if (event.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)){
            return false;
        }
        const QString text = event.text();
        if (text.isEmpty() || !text[0].isPrint() || (text[0] == ' ' && m_query.isEmpty())){
            return false;
        }
        set_query(m_query + text);
        return true;
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (!m_query.isEmpty()){
            set_query(QString());
        }else{
            canvas.go_room("now");
        }
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        (void)at;
        m_scroll.target = std::max(0.0, std::min(m_most, m_scroll.target - delta / 120.0 * 96));
        return true;
    }

private:
    //  The console whose games are shown: none chosen yet counts as the Switch.
    static QString console_shown(const Canvas& canvas){
        return canvas.console_code().isEmpty() ? QString("switch") : canvas.console_code();
    }
    void set_query(const QString& query){
        m_query = query;
        m_scroll.jump(0);
    }
    bool move(Canvas& canvas, int key){
        std::vector<QString> ids;
        for (int game : m_order){
            ids.push_back("game:" + QString::number(game));
        }
        if (!m_query.isEmpty() || ids.empty()){
            return false;
        }
        int at = -1;
        for (size_t c = 0; c < ids.size(); c++){
            if (ids[c] == canvas.focus_id()){
                at = (int)c;
            }
        }
        const int step = key == Qt::Key_Left ? -1 : key == Qt::Key_Right ? 1 : key == Qt::Key_Up ? -COLUMNS : COLUMNS;
        at = at < 0 ? 0 : std::max(0, std::min((int)ids.size() - 1, at + step));
        canvas.set_focus_id(ids[(size_t)at]);
        const double y = m_grid + (at / COLUMNS) * STEP_Y;
        if (y - m_scroll.target < 0){
            m_scroll.target = std::max(0.0, y - 20);
        }else if (y + STEP_Y - m_scroll.target > 780){
            m_scroll.target = std::min(m_most, y + STEP_Y - 780);
        }
        return true;
    }

    void paint_all(Canvas& canvas, Kit& kit, const QRectF& area){
        const Skin& s = kit.s;
        double y = area.top() + 8 - m_scroll.value;
        const double start = y;
        if (!canvas.resume_program().isEmpty() && !canvas.resume_game().isEmpty()){
            const QRectF r(36, y, 1260, 104);
            const bool over = kit.hit("resume-open", r);
            kit.box(r, 18, s.panel, over || canvas.focused("resume-open") ? NEW_BLUE : QColor(), 2);
            kit.picture(game_picture(canvas.resume_game()), QRectF(r.left() + 10, r.top() + 10, 134, 84), 11);
            kit.text(T("Go on where you were"), r.left() + 166, r.top() + 28, 15, 500, s.mut);
            kit.head(canvas.resume_program(), r.left() + 166, r.top() + 54, 30, s.tx, 760);
            kit.text(short_game_name(canvas.resume_game()), r.left() + 166, r.top() + 82, 15, 500, s.mut, Qt::AlignLeft, 760);
            const double w = Kit::button_w(T("Continue"), true) + 16;
            kit.button("resume", T("Continue"), QRectF(r.right() - w - 20, r.top() + 27, w, 50), Press::BLUE, "play");
            y += 104 + 26;
        }
        m_grid = y - start + 8;
        for (size_t c = 0; c < m_order.size(); c++){
            const int game = m_order[c];
            const HomeGame& info = canvas.request().games[(size_t)game];
            const QRectF r(36 + (double)(c % COLUMNS) * STEP_X, y + (double)(c / COLUMNS) * STEP_Y, 196, 172);
            if (r.bottom() < area.top() || r.top() > area.bottom()){
                continue;
            }
            const QString id = "game:" + QString::number(game);
            const bool over = kit.hit(id, r.intersected(area));
            const QRectF art(r.left(), r.top(), 196, 122);
            if (over){
                kit.box(art.adjusted(-4, -4, 4, 4), 19, QColor(), NEW_BLUE, 2.4);
            }
            kit.picture(game_picture(info.name), art, 15);
            kit.focus(id, art, 15);
            kit.text(short_game_name(info.name), r.left() + 2, art.bottom() + 20, 16, 600, s.tx, Qt::AlignLeft, 192);
            const int programs = programs_on_console(canvas.request().games, canvas.request().programs, game, console_shown(canvas));
            kit.text(programs == 1 ? T("1 program") : T("%1 programs").arg(programs), r.left() + 2, art.bottom() + 41, 14, 500, s.mut);
        }
        const double rows = std::ceil((double)m_order.size() / COLUMNS);
        m_most = std::max(0.0, (y - start) + rows * STEP_Y + 20 - area.height());
        if (m_order.empty()){
            kit.text(T("There are no games for this console yet."), 36, y + 30, 20, 500, s.mut);
        }
    }

    //  Games and programs that have all of the words.
    void paint_found(Canvas& canvas, Kit& kit, const QRectF& area){
        const Skin& s = kit.s;
        const QStringList words = m_query.split(' ', Qt::SkipEmptyParts);
        auto has = [&](const QString& text){
            for (const QString& word : words){
                if (!text.contains(word, Qt::CaseInsensitive)){
                    return false;
                }
            }
            return true;
        };
        double y = area.top() + 10 - m_scroll.value;
        const double start = y;
        std::vector<int> games;
        for (int game : m_order){
            if (has(canvas.request().games[(size_t)game].name)){
                games.push_back(game);
            }
        }
        for (size_t c = 0; c < games.size() && c < 6; c++){
            const HomeGame& info = canvas.request().games[(size_t)games[c]];
            const QRectF r(36 + (double)c * STEP_X, y, 196, 160);
            const QString id = "game:" + QString::number(games[c]);
            const bool over = kit.hit(id, r);
            const QRectF art(r.left(), r.top(), 196, 122);
            if (over){
                kit.box(art.adjusted(-4, -4, 4, 4), 19, QColor(), NEW_BLUE, 2.4);
            }
            kit.picture(game_picture(info.name), art, 15);
            kit.focus(id, art, 15);
            kit.text(short_game_name(info.name), r.left() + 2, art.bottom() + 20, 16, 600, s.tx, Qt::AlignLeft, 192);
        }
        if (!games.empty()){
            y += 178;
        }
        size_t found = 0;
        const std::vector<HomeProgram>& programs = canvas.request().programs;
        for (size_t c = 0; c < programs.size(); c++){
            const HomeProgram& program = programs[c];
            if (program.game < 0 || std::find(m_order.begin(), m_order.end(), program.game) == m_order.end()){
                continue;
            }
            if (!program_is_for_console(program, canvas.request().games[(size_t)program.game], console_shown(canvas))){
                continue;
            }
            const QString& game = canvas.request().games[(size_t)program.game].name;
            if (!has(game + " " + program.name + " " + program.description + " " + tr_ui(program.name))){
                continue;
            }
            found++;
            if (found > 60){
                break;
            }
            const QRectF r(36, y, 1260, 62);
            y += 68;
            if (r.bottom() < area.top() || r.top() > area.bottom()){
                continue;
            }
            const QString id = "found:" + QString::number(c);
            const bool over = kit.hit(id, r.intersected(area));
            kit.box(r, 14, over ? s.ctl : s.panel);
            kit.picture(game_picture(game), QRectF(r.left() + 8, r.top() + 8, 74, 46), 8);
            const double name_w = kit.text(program.name, r.left() + 100, r.top() + 22, 18, 600, is_ai_program(program) ? NEW_AI : s.tx, Qt::AlignLeft, 560);
            kit.text(short_game_name(game), r.left() + 114 + name_w, r.top() + 22, 15, 500, s.dim, Qt::AlignLeft, 400);
            kit.text(program.description.simplified(), r.left() + 100, r.top() + 44, 15, 500, s.mut, Qt::AlignLeft, 1100);
            kit.icon("forward", r.right() - 28, r.center().y(), 18, s.mut, 2.4);
            kit.focus(id, r, 14);
        }
        m_most = std::max(0.0, y - start + 20 - area.height());
        if (games.empty() && found == 0){
            kit.text(T("Nothing with \"%1\". Try one word, such as \"shiny\" or \"story\".").arg(m_query), 36, area.top() + 40, 20, 500, s.mut);
        }
    }

    static constexpr int COLUMNS = 6;
    static constexpr double STEP_X = 213;
    static constexpr double STEP_Y = 186;
    Canvas* m_canvas;
    std::vector<int> m_order;
    QString m_query;
    Smooth m_scroll;
    double m_most = 0;
    double m_grid = 0;
};



//  ---------------------------------------------------------------------
//  A game: its programs, and the stage while one of them runs
//  ---------------------------------------------------------------------

//  The running, the pictures, the options, the log and the timeline are those
//  of ProgramsPage; this is what it looks like. Two looks: to choose (the
//  programs, and what the picked one does), and the stage (its picture, large,
//  with what happens next to it) as soon as something runs here.
class GameRoom : public ProgramsPage{
public:
    GameRoom(Canvas& canvas, int game, const QString& picked = QString(), bool run = false)
        : ProgramsPage(canvas, game, picked, run)
    {
        //  The first that can be started, not the settings of the game.
        for (size_t c = 0; picked.isEmpty() && c < m_view.size(); c++){
            if (m_programs[(size_t)m_view[c]].runs){
                select_view((int)c);
                break;
            }
        }
        open_options();
        m_look = run;
    }

    virtual bool is_room() const override{
        return true;
    }
    virtual const char* arm() const override{
        return "games";
    }
    virtual bool shows_menu() const override{
        return false;
    }
    virtual bool is_trade_room() const{
        return false;
    }
    virtual bool covers_all() const override{
        return m_video_full && m_full.value > 0.98;
    }
    virtual bool plays() const override{
        return running_here() || m_restart_at_msec != 0 || !m_autostart.isEmpty();
    }
    virtual bool stays() const override{
        return plays() || !m_error_card.isEmpty();
    }
    virtual void park(Canvas& canvas, bool away) override{
        if (away){
            if (m_keys_on || m_run == RunState::PLAYING){
                keys_off(canvas, true);
            }
            m_video_full = false;
            m_full.jump(0);
            m_source_open = false;
            m_advice_open = false;
            flush_options();
            canvas.set_cursor_hidden(false);
            if (m_host != nullptr && !m_host->isHidden()){
                m_host->hide();
            }
        }
        m_away_now = away;
    }
    virtual PlayNow playing() const override{
        PlayNow out;
        out.on = running_here() && m_run != RunState::PLAYING;
        const HomeProgram* program = selected_program();
        const QString name = !m_run_program.isEmpty() ? m_run_program : program != nullptr ? program->name : QString();
        out.game = m_game_name;
        out.program = name;
        if (m_input.has_picture()){
            out.picture = m_input.picture();
            out.fps = m_input.live() ? m_input.fps() : 0;
        }
        out.sound = m_input.audio_ok();
        out.since = m_run_started_msec;
        //  (A start that was refused did not play: nothing stopped.)
        out.error = running_here() || m_not_started ? QString() : m_error_card;
        out.can_stop = m_run == RunState::RUNNING;
        out.stopping = m_run == RunState::STOPPING;
        out.doing = doing_text();
        return out;
    }

    virtual bool calm(double t) const override{
        return ProgramsPage::calm(t) && m_two.value == m_two.target && !m_shot_wanted && m_won_time < 0;
    }
    virtual double calm_interval() const override{
        return stage_now() ? 0.4 : 0.2;
    }
    virtual bool can_paint_part() const override{
        return !m_video_full && m_full.value <= 0.004 && !m_source_open && m_error_card.isEmpty() && m_won_time < 0;
    }
    virtual void paint_part(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        if (stage_now()){
            paint_picture(canvas, kit, STAGE, 18);
        }else{
            kit.p.fillRect(PREVIEW.adjusted(-4, -4, 4, 4), kit.s.panel);
            paint_picture(canvas, kit, PREVIEW, 13);
        }
    }

    virtual void step(double dt) override{
        ProgramsPage::step(dt);
        m_two.step(dt, 16.0);
        m_events_wait += dt;
        if (m_events_wait >= 0.25){
            m_events_wait = 0;
            look_what_happens();
            if (m_canvas != nullptr && !m_input.phone() && !m_input.no_card()){
                const int index = m_input.video_index();
                m_canvas->know_devices(
                    m_board_ok ? m_board_port : QString(),
                    index >= 0 && index < m_input.video_names().size() ? m_input.video_names()[index] : QString()
                );
            }
        }
        step_shot();
        if (m_won_time >= 0){
            m_won_time += dt;
            if (m_won_time > WON_LANDS){
                m_won_time = -1;
            }
        }
        if (m_selected != m_seen_selected){
            m_seen_selected = m_selected;
            show_picked();
        }
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        relayout();
        if (m_video_full && m_full.value > 0.98){
            paint_video_full(canvas, painter);
            return;
        }
        {
            Kit kit(canvas, painter);
            if (stage_now()){
                paint_stage(canvas, kit);
                paint_won(kit);
            }else{
                paint_choose(canvas, kit);
            }
            if (m_source_open){
                paint_source_list(canvas, kit);
            }
            if (m_toast_left > 0){
                paint_note(kit, m_toast, std::min(1.0, m_toast_left / 0.3));
            }
        }
        if (m_full.value > 0.004){
            paint_video_full(canvas, painter);
        }
    }
    static void paint_note(Kit& kit, const QString& words, double alpha){
        const QFont font = ui_font(17, 600);
        const QStringList lines = wrap_text(font, words, 760);
        double w = 0;
        for (const QString& line : lines){
            w = std::max(w, text_width(font, line));
        }
        const double h = 24 + lines.size() * 24;
        const QRectF r(666 - w / 2 - 24, 868 - h, w + 48, h);
        const double old = kit.p.opacity();
        kit.p.setOpacity(old * alpha);
        kit.box(r, std::min(22.0, h / 2), QColor(0x26, 0x2b, 0x35), QColor(255, 255, 255, 50));
        for (int c = 0; c < (int)lines.size(); c++){
            kit.text(lines[c], r.center().x(), r.top() + 24 + c * 24, 17, 600, Qt::white, Qt::AlignHCenter);
        }
        kit.p.setOpacity(old);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "room-back"){
            if (stage_now() && !plays()){
                m_look = false;
                m_error_card.clear();
                cancel_auto_restart();
            }else{
                canvas.go_room(stage_now() ? "now" : "games");
            }
        }else if (id == "look"){
            m_look = true;
            canvas.set_focus_id("start");
        }else if (id.startsWith("tab:")){
            m_tab = id.mid(4).toInt();
            m_log_offset = 0;
        }else if (id.startsWith("low:")){
            m_low = id.mid(4);
        }else if (id == "tell:send"){
            send_tell();
        }else if (id == "tell:field"){
            if (m_keys_on){
                keys_off(canvas, true);
            }
        }else if (id == "shot"){
            m_shot_wanted = m_input.has_picture();
            m_shot_clock.start();
        }else if (id == "full-page"){
            if (const HomeProgram* program = selected_program(); program != nullptr && !running_here()){
                flush_options();
                canvas.open_program_page(m_game, program->name, false);
            }
        }else if (id == "to-trade"){
            canvas.go_room("trade");
        }else if (id == "to-collection"){
            canvas.go_room("collection:" + collection_game());
        }else if (id == "errcard:close"){
            ProgramsPage::activate(canvas, id);
            m_look = false;
        }else if (id == "errcard:again"){
            start(canvas);
        }else{
            ProgramsPage::activate(canvas, id);
        }
    }
    //  While an AI plays, what is typed goes into "Tell the AI something".
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        if (ai_here() && !m_keys_on && !m_video_full && !m_source_open && tell_key(event)){
            return true;
        }
        return ProgramsPage::key(canvas, event);
    }
    //  A double-click on a program: exactly the same as Start.
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("prog:") && !running_here()){
            select(id.mid(5).toInt());
            if (is_trade()){
                canvas.go_room("trade");
                return;
            }
        }
        ProgramsPage::double_activate(canvas, id);
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (m_video_full){
            toggle_video_full();
        }else if (m_source_open){
            m_source_open = false;
        }else if (stage_now()){
            activate(canvas, "room-back");
        }else if (!m_query.isEmpty()){
            set_query(QString());
        }else{
            canvas.go_room("games");
        }
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        const double notches = delta / 120.0;
        if (!stage_now()){
            m_two.target = std::max(0.0, std::min(m_two_most, m_two.target - notches * 2 * ROW));
            return true;
        }
        if (m_tab == 1){
            m_log_offset = std::max(0, std::min(std::max(0, (int)visible_lines().size() - 6), m_log_offset + (int)std::lround(notches * 3)));
        }else{
            m_event_offset = std::max(0, std::min(std::max(0, (int)m_events.size() - 4), m_event_offset - (int)std::lround(notches * 2)));
        }
        (void)at;
        return true;
    }
    virtual QString tip(const QString& id) const override{
        if (id.startsWith("prog:")){
            const int view = id.mid(5).toInt();
            if (view >= 0 && view < (int)m_view.size()){
                const HomeProgram& program = m_programs[(size_t)m_view[(size_t)view]];
                return program.name + "\n" + program.description;
            }
        }
        return ProgramsPage::tip(id);
    }
    virtual QString state() const override{
        return QString("look=") + (stage_now() ? "stage" : "choose") + ";tab=" + QString::number(m_tab) +
            ";events=" + QString::number(m_events.size()) + (m_won_time >= 0 ? ";won=" + QString::number(m_won) : QString()) +
            ";" + ProgramsPage::state();
    }

protected:
    bool stage_now() const{
        return plays() || m_look || !m_error_card.isEmpty();
    }
    bool is_trade() const{
        const HomeProgram* program = selected_program();
        return program != nullptr && program->name == TRADE_PROGRAM;
    }

    //  ---- places

    static constexpr double ROW = 56;
    const QRectF STAGE{24, 76, 880, 495};
    const QRectF LOW{24, 644, 880, 236};
    const QRectF SIDE{914, 76, 394, 804};
    const QRectF DETAIL{650, 84, 646, 796};
    const QRectF PREVIEW{978, 100, 302, 170};
    const QRectF LIST{36, 92, 598, 792};

    virtual void relayout() override{
        m_video_rect = Kit::on_canvas(stage_now() ? STAGE : PREVIEW);
        m_lanes_rect = Kit::on_canvas(LOW);
        m_log_rect = QRectF();
        m_checks_rect = QRectF();
        m_options_rect = QRectF();
        m_over = 1;
        const double head = 50;
        const double foot = 40;
        m_lane_h = std::max(24.0, (m_lanes_rect.height() - head - foot) / LANE_COUNT);
        m_lane_y0 = m_lanes_rect.top() + head;
        m_cx0 = m_lanes_rect.left() + 260;
        m_cx1 = m_lanes_rect.right() - 23;
        set_width();
    }
    void set_width(){
        if (m_canvas == nullptr){
            return;
        }
        const double scale = m_canvas->window_scale() * m_canvas->devicePixelRatioF();
        const double drawn = m_shot_wanted ? 1920 / scale : m_video_full ? m_canvas->screen_rect().width()
            : m_away_now ? 806 * KIT : m_video_rect.width();
        m_input.set_preview_width((int)std::ceil(drawn * scale));
    }

    //  ---- the options

    static QString sheet_for(QString sheet, bool dark){
        sheet.replace(ORANGE.name(), NEW_BLUE.name());
        if (dark){
            return sheet;
        }
        sheet.replace("rgba(255,255,255,", "rgba(20,24,32,");
        sheet.replace("#f2f2f2", "#14161a");
        sheet.replace("color:#ffffff", "color:#14161a");
        sheet.replace("#26262a", "#eef1f5");
        sheet.replace("#2f2f34", "#d9dee6");
        sheet.replace("#444444", "#c4cad4");
        sheet.replace("#555555", "#c4cad4");
        return sheet;
    }
    virtual void ensure_host() override{
        const bool fresh = m_host == nullptr;
        ProgramsPage::ensure_host();
        if (fresh){
            m_sheet = m_host->styleSheet();
        }
        if (fresh || m_sheet_dark != skin().dark){
            m_sheet_dark = skin().dark;
            m_host->setStyleSheet(sheet_for(m_sheet, m_sheet_dark));
        }
    }
    virtual void place_options() override{
        if (m_host == nullptr){
            return;
        }
        if (m_sheet_dark != skin().dark){
            ensure_host();
        }
        if (m_host->isEnabled() == running_here()){
            m_host->setEnabled(!running_here());
        }
        const bool show = m_options != nullptr && !m_away_now && !stage_now() && m_open.value >= 0.995 && !is_trade()
            && m_canvas->page_fade() >= 0.98 && !m_video_full && m_full.value < 0.01 && !m_source_open && !m_canvas->covered_by_new();
        if (!show){
            if (!m_host->isHidden()){
                m_host->hide();
            }
            return;
        }
        const QRect geometry = m_canvas->window_rect(Kit::on_canvas(QRectF(666, m_options_top, 620, 796 - m_options_top)));
        if (m_host->geometry() != geometry){
            m_host->setGeometry(geometry);
        }
        const int font_px = std::max(9, (int)std::lround(19.0 * m_canvas->window_scale()));
        if (font_px != m_host_font){
            m_host_font = font_px;
            m_host->setFont(ui_font(font_px, 500));
        }
        if (m_host->isHidden()){
            m_host->show();
        }
    }

    //  ---- the picture

    void paint_picture(Canvas& canvas, Kit& kit, const QRectF& r, double radius){
        const bool large = r.width() > 500;
        const QImage& image = m_input.picture();
        if (m_input.has_picture() && !image.isNull()){
            const double old = kit.p.opacity();
            kit.box(r, radius, QColor(6, 6, 8));
            kit.p.setOpacity(old * (m_input.live() ? 1.0 : 0.45));
            kit.live_picture(image, r, radius);
            kit.p.setOpacity(old);
            const bool upright = image.height() > image.width();
            QRectF shown = r;
            if (upright){
                const double w = r.height() * image.width() / image.height();
                shown = QRectF(r.center().x() - w / 2, r.top(), w, r.height());
            }
            if (large && m_input.phone() && m_input.live() && !m_video_full){
                m_phone_target = Kit::on_canvas(shown);
                canvas.add_hit("drag:phone", m_phone_target, true, false);
            }else if (large && picture_plays(canvas)){
                canvas.add_hit("play-picture", Kit::on_canvas(shown), true, false);
            }
        }else{
            kit.box(r, radius, QColor(10, 11, 14));
            const QString why = m_input.phone() ? (m_input.error().isEmpty() ? T("Waiting for the phone.") : m_input.error())
                : m_input.card_missing() ? m_input.card_notice()
                : m_input.no_card() ? m_input.no_card_text()
                : m_input.video_names().isEmpty() ? T("Connect a capture card.")
                : m_input.error().isEmpty() ? T("Waiting for the card.") : m_input.error();
            const double px = large ? 19 : 14;
            const QStringList lines = wrap_text(ui_font(px, 500), why, r.width() - 40);
            //  (More than three lines: a little higher, so that they fit.)
            const int most = large ? 6 : m_input.network() ? 5 : 3;
            const double up = large || lines.size() <= 3 ? 0 : px * 1.35 * (double)(std::min((int)lines.size(), most) - 3) / 2 + 4;
            kit.text(T("No picture"), r.center().x(), r.center().y() - (large ? 26 : 18) - up, large ? 26 : 18, 600, QColor(255, 255, 255, 215), Qt::AlignHCenter);
            double y = r.center().y() + (large ? 8 : 4) - up;
            int count = 0;
            for (const QString& line : lines){
                kit.text(line, r.center().x(), y, px, 500, QColor(255, 255, 255, 150), Qt::AlignHCenter);
                y += px * 1.35;
                if (++count >= most){
                    break;
                }
            }
        }
        if (large && (m_input.video_index() >= 0 || m_shows_game || (m_input.network() && m_input.has_picture()))){
            const bool live = m_input.live() && !m_input.bars();
            const QString text = live ? T("Live") + (m_input.picture_size().isEmpty() ? QString() : "  " + picture_note()) : T("No signal");
            const double w = text_width(ui_font(15, 600), text) + 40;
            const QRectF pill(r.left() + 14, r.top() + 14, w, 30);
            kit.box(pill, 15, QColor(14, 15, 18, 215));
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(live ? NEW_OK : NEW_WARN);
            kit.p.drawEllipse(QPointF(pill.left() + 16, pill.center().y()), 4.5, 4.5);
            kit.text(text, pill.left() + 28, pill.center().y(), 15, 600, Qt::white);
        }
    }

    //  Which picture: the capture cards of this computer.
    void paint_source_list(Canvas& canvas, Kit& kit){
        const QStringList& names = m_input.video_names();
        const int shown = std::min((int)names.size(), 8);
        const double h = 16 + shown * 42;
        const QRectF r = stage_now() ? QRectF(STAGE.left() + 14, STAGE.bottom() - 14 - h, 340, h) : QRectF(PREVIEW.right() - 340, PREVIEW.bottom() + 46, 340, h);
        canvas.add_hit("source", Kit::on_canvas(QRectF(-SIDE_W, 0, 1600, 900)), true, false);
        kit.box(r, 16, kit.s.ctl, kit.s.line, 1.6);
        for (int c = 0; c < shown; c++){
            const QRectF row(r.left() + 8, r.top() + 8 + c * 42, r.width() - 16, 40);
            const QString id = "src:" + QString::number(c);
            const bool over = kit.hit(id, row, true, false);
            if (over || c == m_input.video_index()){
                kit.box(row, 10, c == m_input.video_index() ? NEW_BLUE : kit.s.panel);
            }
            kit.text(names[c], row.left() + 14, row.center().y(), 16, 600, c == m_input.video_index() ? NEW_ON_BLUE : kit.s.tx, Qt::AlignLeft, row.width() - 28);
        }
    }

    //  ---- to choose

    struct Place{
        const Item* item;
        QRectF r;
    };
    std::vector<Place> places(double& height) const{
        std::vector<Place> out;
        double y = 0;
        int column = 0;
        for (const Item& item : m_items){
            if (item.header){
                if (column == 1){
                    y += ROW;
                    column = 0;
                }
                out.push_back({&item, QRectF(LIST.left(), y + 6, LIST.width(), 34)});
                y += 42;
                continue;
            }
            out.push_back({&item, QRectF(LIST.left() + column * 302, y, 290, ROW - 6)});
            column++;
            if (column == 2){
                column = 0;
                y += ROW;
            }
        }
        if (column == 1){
            y += ROW;
        }
        height = y;
        return out;
    }
    //  The picked one, on the screen (the arrow keys).
    void show_picked(){
        double height = 0;
        for (const Place& place : places(height)){
            if (!place.item->header && place.item->view == m_selected){
                if (place.r.top() - 46 < m_two.target){
                    m_two.target = std::max(0.0, place.r.top() - 46);
                }else if (place.r.bottom() > m_two.target + LIST.height()){
                    m_two.target = place.r.bottom() - LIST.height();
                }
            }
        }
    }
    void paint_back(Kit& kit){
        const QRectF r(24, 26, 44, 44);
        const bool over = kit.hit("room-back", r);
        kit.box(r, 13, over ? kit.s.ctl : kit.s.panel);
        kit.icon("back", r.center().x(), r.center().y(), 20, kit.s.tx, 2.4);
        kit.focus("room-back", r, 13);
    }

    //  The game as the collection knows it ("PokemonFRLG"); empty: no such game.
    QString collection_game() const{
        for (const HomeProgram& program : m_programs){
            const QString game = program.id.left(program.id.indexOf(':'));
            if (!game.isEmpty() && Collection::CollectionData::instance().game(game.toStdString()) != nullptr){
                return game;
            }
        }
        return QString();
    }

    void paint_choose(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        paint_back(kit);
        const double title_w = kit.head(short_game_name(m_game_name), 88, 50, 46, s.tx, 560);
        const double count_w = kit.text(m_programs.size() == 1 ? T("1 program") : T("%1 programs").arg((int)m_programs.size()), 88 + title_w + 18, 54, 16, 500, s.mut);
        if (!collection_game().isEmpty()){
            //  Its name only where there is room for it.
            const QString words = T("Collection");
            const double x = 88 + title_w + 18 + count_w + 18;
            const double w = text_width(ui_font(15.5, 600), words) + 58;
            const bool wide = x + w < 862;
            const QRectF r(x, 32, wide ? w : 40, 38);
            const bool over = kit.hit("to-collection", r);
            kit.box(r, 19, over ? s.ctl : s.panel);
            kit.icon("ball", r.left() + 20, r.center().y(), 20, over ? NEW_BLUE : s.mut, 2);
            if (wide){
                kit.text(words, r.left() + 38, r.center().y(), 15.5, 600, s.mut);
            }
            kit.focus("to-collection", r, 19);
        }
        GamesRoom::paint_field(kit, canvas, QRectF(876, 24, 420, 48), m_query, T("Search in this game"), "search", "search-clear");

        double height = 0;
        const std::vector<Place> all = places(height);
        m_two_most = std::max(0.0, height + 20 - LIST.height());
        m_two.target = std::min(m_two.target, m_two_most);
        const QRectF area = LIST.adjusted(-8, 0, 8, 0);
        kit.p.save();
        kit.p.setClipRect(area, Qt::IntersectClip);
        const double top = LIST.top() + 4 - m_two.value;
        for (const Place& place : all){
            const QRectF r = place.r.translated(0, top);
            if (r.bottom() < area.top() || r.top() > area.bottom()){
                continue;
            }
            if (place.item->header){
                kit.text(section_title(place.item->text), r.left() + 4, r.center().y(), 15, 600, s.mut, Qt::AlignLeft, r.width());
                continue;
            }
            const HomeProgram& program = m_programs[(size_t)m_view[(size_t)place.item->view]];
            const QString id = "prog:" + QString::number(place.item->view);
            const bool picked = place.item->view == m_selected;
            const bool over = kit.hit(id, r.intersected(area), true, false);
            const bool ai = is_ai_program(program);
            kit.box(r, 13, picked ? with_alpha(ai ? NEW_AI : NEW_BLUE, s.dark ? 0.2 : 0.16) : over ? s.ctl : s.panel, picked ? (ai ? NEW_AI : NEW_BLUE) : QColor(), 1.8);
            const bool favorite = is_favorite(program);
            const QRectF star(r.left() + 6, r.top() + 8, 32, r.height() - 16);
            const QString star_id = "star:" + QString::number(place.item->view);
            const bool star_over = !program.id.isEmpty() && kit.hit(star_id, star.intersected(area), true, false);
            draw_star(kit.p, star.center(), 8.5, favorite ? NEW_WARN : star_over ? s.tx : s.dim, favorite);
            const QString tag = ai ? QString() : program.tag;
            kit.text(program.name, r.left() + 46, r.center().y() - (tag.isEmpty() ? 0 : 8), 16, 600, ai ? NEW_AI : s.tx, Qt::AlignLeft, r.width() - 58);
            if (!tag.isEmpty()){
                kit.text(T(tag.toUtf8().constData()), r.left() + 46, r.center().y() + 12, 13, 500, s.dim, Qt::AlignLeft, r.width() - 58);
            }
        }
        kit.p.restore();
        if (m_view.empty()){
            kit.text(T("No program with \"%1\".").arg(m_query), LIST.left(), LIST.top() + 30, 18, 500, s.mut);
        }
        paint_detail_new(canvas, kit);
    }

    void paint_detail_new(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        kit.box(DETAIL, 22, s.panel);
        kit.picture(game_picture(m_game_name), QRectF(666, 100, 300, 170), 13);
        paint_picture(canvas, kit, PREVIEW, 13);
        {
            const bool over = kit.hit("look", PREVIEW);
            if (over || canvas.focused("look")){
                kit.box(PREVIEW, 13, QColor(), NEW_BLUE, 2.4);
            }
            if (m_input.has_picture()){
                const QRectF button(PREVIEW.right() - 40, PREVIEW.bottom() - 40, 32, 32);
                kit.box(button, 10, QColor(14, 15, 18, 215));
                kit.icon("big", button.center().x(), button.center().y(), 16, Qt::white, 2.2);
            }
        }
        //  What the picture comes from, and the board.
        double y = 290;
        {
            const QString source = m_shows_game ? T("Built-in emulator")
                : m_input.no_card() ? m_input.no_card_source()
                : m_input.phone() ? T("Phone (USB)")
                : m_input.video_index() >= 0 && m_input.video_index() < m_input.video_names().size() ? m_input.video_names()[m_input.video_index()]
                : m_input.card_missing() ? m_input.missing_card() : T("No capture card");
            const bool list = m_input.video_names().size() > (m_input.missing_card().isEmpty() ? 1 : 0);
            const QRectF r(978, 276, 302, 30);
            const bool over = list && kit.hit("source", r);
            const bool live = m_input.live() && !m_input.bars();
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(live ? NEW_OK : m_input.no_card() ? s.dim : NEW_WARN);
            kit.p.drawEllipse(QPointF(r.left() + 7, y + 1), 5, 5);
            const int press = m_shows_game ? -1 : m_input.console_button();
            const QString words = press == 1 ? T("Stop the picture") : T("Show the picture");
            const double button_w = press < 0 ? 0 : text_width(ui_font(14, 600), words) + 22;
            const double w = kit.text(source, r.left() + 20, y + 1, 15, 500, over ? s.tx : s.mut, Qt::AlignLeft, std::min(250.0, r.width() - 26 - button_w));
            if (press >= 0){
                const QRectF button(r.right() - button_w, r.top() + 1, button_w, 28);
                const bool on = kit.hit("console-picture", button);
                kit.box(button, 9, on ? s.ctl : QColor(), s.line, 1.4);
                if (canvas.focused("console-picture")){
                    kit.box(button, 9, QColor(), NEW_BLUE, 2.2);
                }
                kit.text(words, button.center().x(), button.center().y(), 14, 600, s.tx, Qt::AlignHCenter);
            }
            if (list){
                kit.icon("down", r.left() + 34 + w, y + 2, 13, over ? s.tx : s.mut, 2.4);
            }
            const QColor board = m_board_ok ? NEW_OK : m_board_name.isEmpty() ? NEW_BAD : NEW_WARN;
            if (!m_input.phone() && !m_input.no_card()){
                kit.p.setPen(Qt::NoPen);
                kit.p.setBrush(board);
                kit.p.drawEllipse(QPointF(673, y + 1), 5, 5);
                kit.text(m_board_name.isEmpty() ? T("No board found") : m_board_name, 686, y + 1, 15, 500, s.mut, Qt::AlignLeft, 276);
            }
        }
        const HomeProgram* program = selected_program();
        if (program == nullptr){
            kit.text(T("Pick a program on the left."), 666, 350, 19, 500, s.mut);
            m_options_top = 400;
            return;
        }
        const bool ai = is_ai_program(*program);
        y = 334;
        double room = 614;
        if (!program->tag.isEmpty()){
            const QString tag = ai ? QString("AI Plays") : T(program->tag.toUtf8().constData());
            const double w = text_width(ui_font(14, 600), tag) + 24;
            const QRectF chip(1280 - w, y - 14, w, 28);
            kit.box(chip, 14, QColor(), ai ? NEW_AI : s.line, 1.6);
            kit.text(tag, chip.center().x(), chip.center().y(), 14, 600, ai ? NEW_AI : s.mut, Qt::AlignHCenter);
            room -= w + 14;
        }
        kit.head(program->name, 666, y, 36, ai ? NEW_AI : s.tx, room);
        y = kit.para(program->description.simplified(), 666, y + 24, 614, 16, s.mut, 22, 3);
        const QString usual = !program->runs || program->id.isEmpty() ? QString()
            : TimeLeft::usual_line(TimeLeft::usual(program->id.toStdString(), program->name.toStdString()));
        if (!usual.isEmpty()){
            kit.text(usual, 666, y + 19, 16, 600, s.tx, Qt::AlignLeft, 614);
            y += 32;
        }
        //  The picture is too small for words: what is wrong with it is said here.
        //  (Without a picture it is said in its place.)
        const QString notice = m_input.has_picture() ? m_input.card_notice() : QString();
        if (!notice.isEmpty()){
            y = kit.para(notice, 666, y + 8, 614, 15, NEW_WARN, 20, 4);
        }
        m_options_top = y + 10;

        if (is_trade()){
            y = kit.para(T("This one has a screen of its own: two Switches next to each other, with the Pokémon that evolve only by trading."), 666, y + 20, 600, 18, s.tx, 27, 4);
            swap_picture(kit, QRectF(666, y + 24, 614, 220));
            kit.button("to-trade", T("Open link trade"), QRectF(666, 812, 250, 54), Press::BLUE, "swap");
        }else{
            if (options_offered() && m_options == nullptr && options_state_name() == "loading"){
                kit.text(T("The options come in a moment"), 666, y + 34, 16, 500, s.dim);
            }
            const QString words = program->runs ? T("Start") : T("These are settings: nothing to start");
            const double w = std::max(190.0, Kit::button_w(words, true));
            kit.button("start", words, QRectF(666, 812, w, 54), ai ? Press::AI : Press::BLUE, program->runs ? "play" : QString(), program->runs, 20);
            const QString more = T("Everything on one page");
            kit.button("full-page", more, QRectF(666 + w + 12, 812, Kit::button_w(more, true), 54), Press::PLAIN, "gear");
        }
    }
    //  Two Switches with a cable between them.
    static void swap_picture(Kit& kit, const QRectF& r){
        kit.box(r, 16, kit.s.dark ? QColor(0x12, 0x14, 0x18) : QColor(0xe6, 0xea, 0xf0));
        machine(kit, "switch", r.left() + 130, r.center().y(), 150, kit.s.mut);
        machine(kit, "switch", r.right() - 130, r.center().y(), 150, kit.s.mut);
        kit.line(r.left() + 222, r.center().y(), r.right() - 222, r.center().y(), NEW_BLUE, 3);
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(NEW_BLUE);
        kit.p.drawEllipse(r.center(), 27, 27);
        kit.icon("swap", r.center().x(), r.center().y(), 26, NEW_ON_BLUE, 2.4);
    }

    //  ---- the stage

    void paint_stage(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        paint_back(kit);
        const HomeProgram* program = selected_program();
        const QString name = !m_run_program.isEmpty() && running_here() ? m_run_program : program != nullptr ? program->name : QString();
        const bool ai = program != nullptr && is_ai_program(*program);

        //  The lights, from the right.
        double lights = 1306;
        {
            struct Light{
                QColor color;
                QString words;
            };
            std::vector<Light> all;
            const bool live = m_input.live() && !m_input.bars();
            all.push_back({live ? NEW_OK : NEW_WARN, T("Picture")});
            //  (No sound comes from a console over the network.)
            if (!m_input.network()){
                all.push_back({m_input.audio_ok() ? NEW_OK : NEW_WARN, T("Sound")});
            }
            if (!m_input.phone() && !m_input.no_card()){
                all.push_back({m_board_ok ? NEW_OK : NEW_BAD, T("Board")});
            }
            bool warning = false;
            HealthLamp lamp = HealthLamp::NONE;
            ReactionTime reaction;
            if (!run_health_status(warning, lamp, reaction).isEmpty()){
                all.push_back({lamp == HealthLamp::RED ? NEW_BAD : warning || lamp == HealthLamp::AMBER ? NEW_WARN : NEW_OK, T("PC")});
            }
            for (size_t c = all.size(); c-- > 0;){
                const double w = 17 + text_width(ui_font(15, 500), all[c].words);
                lights -= w;
                kit.lamp(lights, 48, all[c].color, all[c].words, 15);
                lights -= 22;
            }
        }
        const double room = lights - 100;
        kit.head(name, 86, 36, 34, ai ? NEW_AI : s.tx, room);
        QString under = short_game_name(m_game_name);
        if (running_here() && m_run != RunState::PLAYING){
            under += "  ·  " + (m_run == RunState::STARTING ? T("is starting") : m_run == RunState::STOPPING ? T("is stopping")
                : T("plays %1").arg(short_time(QDateTime::currentMSecsSinceEpoch() - m_run_started_msec)));
            const QString left = m_run == RunState::RUNNING ? TimeLeft::short_line(TimeLeft::now()) : QString();
            if (!left.isEmpty()){
                under += "  ·  " + left;
            }
        }else if (m_run == RunState::PLAYING){
            under += "  ·  " + T("The keyboard plays the console");
        }
        kit.text(under, 86, 61, 15, 500, s.mut, Qt::AlignLeft, room);

        paint_picture(canvas, kit, STAGE, 18);
        if (!m_error_card.isEmpty()){
            paint_wrong(kit);
        }else if (!m_video_full){
            paint_card_notice(kit.p, STAGE, 1, 16);
        }
        paint_controls(canvas, kit, ai);
        paint_low(canvas, kit);
        paint_side_panel(canvas, kit);
    }

    void paint_controls(Canvas& canvas, Kit& kit, bool ai){
        const double y = 583;
        const double h = 48;
        double x = 24;
        if (m_run == RunState::RUNNING || m_run == RunState::STOPPING || m_run == RunState::STARTING){
            const QString words = m_run == RunState::STOPPING ? T("Stops...") : m_run == RunState::STARTING ? T("Starts...") : T("Stop");
            const double w = std::max(130.0, Kit::button_w(words, true));
            kit.button("start", words, QRectF(x, y, w, h), Press::RED, "stop", m_run == RunState::RUNNING);
            x += w + 10;
        }else{
            const HomeProgram* program = selected_program();
            const double w = std::max(130.0, Kit::button_w(T("Start"), true));
            kit.button("start", T("Start"), QRectF(x, y, w, h), ai ? Press::AI : Press::BLUE, "play", program != nullptr && program->runs);
            x += w + 10;
        }
        if (m_keys_on || keys_offered(canvas)){
            const QString words = m_keys_on ? T("Give the keyboard back") : T("Play yourself");
            const double w = Kit::button_w(words, true);
            kit.button("play-keys", words, QRectF(x, y, w, h), m_keys_on ? Press::GREEN : Press::PLAIN, "pad");
            x += w + 10;
        }
        const bool picture = m_input.has_picture();
        kit.button("shot", QString(), QRectF(x, y, 54, h), Press::PLAIN, "shot", picture && !m_shot_wanted);
        x += 64;
        kit.button("video-full", QString(), QRectF(x, y, 54, h), Press::PLAIN, "big", picture);
        x += 64;
        if (!running_here() && m_input.video_names().size() > (m_input.missing_card().isEmpty() ? 1 : 0)){
            kit.button("source", QString(), QRectF(x, y, 54, h), Press::PLAIN, "m-card");
            x += 64;
        }
        if (const int press = m_input.console_button(); press >= 0){
            const QString words = press == 1 ? T("Stop the picture") : T("Show the picture");
            const double w = Kit::button_w(words, false);
            kit.button("console-picture", words, QRectF(x, y, w, h), Press::PLAIN);
            x += w + 10;
        }
        //  The sound of the game.
        const double level = m_input.audio_ok() ? m_input.level() : 0;
        for (int c = 0; c < 9; c++){
            const double bar = 6 + c * 2.6;
            kit.box(QRectF(x + 6 + c * 9, y + h / 2 + 13 - bar, 5, bar), 2.5, level > c / 9.0 + 0.02 ? NEW_OK : kit.s.ctl);
        }
        if (story_here()){
            const std::vector<std::pair<QString, QString>> choices{{"low:route", T("Route")}, {"low:lanes", T("Timeline")}};
            double w = 8;
            for (const auto& choice : choices){
                w += text_width(ui_font(17, 600), choice.second) + 40;
            }
            kit.segment(choices, "low:" + (m_low.isEmpty() ? QString("route") : m_low), 904 - w, y + 3);
        }
    }

    bool story_here() const{
        const StoryProgress& story = m_story;
        return story.running && running_here() && story.part_count > 0;
    }

    //  ---- an AI plays

    bool ai_here() const{
        return m_ai.playing && running_here();
    }
    //  The options that it was started with: its goal, what it may cost, and
    //  what it may not do.
    void read_ai_options(){
        const HomeProgram* program = selected_program();
        const QString wanted = (program == nullptr ? QString() : program->name) + QString::number(m_run_started_msec);
        if (wanted == m_ai_options_for){
            return;
        }
        m_ai_options_for = wanted;
        m_ai_goal.clear();
        m_ai_never.clear();
        m_ai_most = 0;
        if (program == nullptr || !m_request->options_text){
            return;
        }
        static const std::pair<const char*, const char*> NEVER[] = {
            {"NO_RELEASE", "Release Pokémon"}, {"NO_SHOP", "Buy or sell"}, {"NO_TRADE", "Trade"},
            {"NO_MASTER_BALL", "Throw a Master Ball"}, {"NO_OPTIONS", "Change the game's options"}, {"NO_NICKNAME", "Give nicknames"},
        };
        const QStringList lines = m_request->options_text(m_game, program->name).split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines){
            const qsizetype colon = line.indexOf(": ");
            const QString key = line.left(colon);
            const QString value = colon < 0 ? QString() : line.mid(colon + 2).trimmed();
            if (key == "GOAL"){
                m_ai_goal = option_words(value);
            }else if (key == "MAX_COST"){
                m_ai_most = value.toDouble();
            }else if (key == "ALLOW_SAVE" && value == "false"){
                m_ai_never.push_back(T("Save the game"));
            }else if (key == "ALLOW_HOME" && value == "false"){
                m_ai_never.push_back(T("Press HOME"));
            }else if (key.startsWith("RULES")){
                for (const auto& [name, words] : NEVER){
                    const qsizetype at = value.indexOf(name);
                    if (at >= 0 && value.mid(at, 30).contains("true")){
                        m_ai_never.push_back(T(words));
                    }
                }
            }
        }
    }
    //  "\"Reach the next town\"" as it is written, without what JSON adds.
    static QString option_words(const QString& value){
        const QJsonArray read = QJsonDocument::fromJson(("[" + value + "]").toUtf8()).array();
        if (read.size() == 1 && read[0].isString()){
            return read[0].toString().simplified();
        }
        return value.simplified();
    }
    void look_at_ai(){
        m_ai = running_here() ? ClaudePlays::ai_now() : ClaudePlays::AiNow();
        //  What it says now has a place of its own; the list has what it said before.
        if (m_ai.said != m_ai_said && (!m_ai.said.empty() || !m_ai.playing)){
            if (!m_ai_said.empty()){
                add_event("star", NEW_AI, QString::fromStdString(m_ai_said).simplified().left(260));
            }
            m_ai_said = m_ai.said;
        }
        if (!m_ai.playing){
            return;
        }
        read_ai_options();
        m_ai_day = 0;
        m_ai_day_most = 0;
        if (Assistant::Service* service = Assistant::Service::instance(); service != nullptr && !m_canvas->test_mode()){
            m_ai_day = service->spending().day(QDate::currentDate());
            m_ai_day_most = service->settings().day_limit_usd;
        }
    }
    //  The last thing it did, in words. Buttons are drawn apart.
    QString ai_act_words() const{
        static const std::pair<const char*, const char*> WORDS[] = {
            {"look", "Looks at the screen"}, {"read_text", "Reads the text"}, {"press", "Presses"}, {"hold", "Holds"},
            {"mash", "Presses again and again"}, {"wait", "Waits"}, {"save_game", "Saves the game"}, {"go_back", "Goes back and tries again"},
            {"touch", "Touches the screen"}, {"tap", "Touches the screen"}, {"swipe", "Swipes"}, {"note", "Writes something down"},
            {"tell_player", "Says something to you"}, {"wait_for_player", "Asks you something"}, {"done", "Says that it is done"},
        };
        for (const auto& [tool, words] : WORDS){
            if (m_ai.tool == tool){
                return T(words);
            }
        }
        return QString::fromStdString(m_ai.tool).replace('_', ' ');
    }

    bool tell_key(QKeyEvent& event){
        const Qt::KeyboardModifiers modifiers = event.modifiers();
        switch (event.key()){
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (m_tell.trimmed().isEmpty()){
                return false;
            }
            send_tell();
            return true;
        case Qt::Key_Escape:
            if (m_tell.isEmpty()){
                return false;
            }
            m_tell.clear();
            return true;
        case Qt::Key_Backspace:
            if (m_tell.isEmpty()){
                return false;
            }
            if (modifiers & Qt::ControlModifier){
                m_tell.clear();
            }else{
                m_tell.chop(1);
            }
            return true;
        default:
            break;
        }
        QString typed = event.text();
        if (event.key() == Qt::Key_V && (modifiers & Qt::ControlModifier)){
            typed = QGuiApplication::clipboard()->text().simplified();
        }else if (modifiers & (Qt::AltModifier | Qt::MetaModifier)){
            if (!(modifiers & Qt::ControlModifier)){    //  (AltGr is both: it types.)
                return false;
            }
        }else if (modifiers & Qt::ControlModifier){
            return false;
        }
        if (typed.isEmpty() || !typed[0].isPrint() || (m_tell.isEmpty() && typed == " ")){
            return false;
        }
        m_tell = (m_tell + typed).left(500);
        return true;
    }
    void send_tell(){
        const QString words = m_tell.simplified();
        if (words.isEmpty()){
            return;
        }
        if (!ClaudePlays::tell_ai(words.toStdString())){
            toast(T("The AI still has to read what you said before."));
            return;
        }
        add_event("chat", NEW_BLUE, T("You: %1").arg(words));
        m_tell.clear();
    }

    void paint_tell(Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(LOW.left(), LOW.top(), LOW.width(), 62);
        kit.box(r, 18, s.panel, NEW_AI, 2);
        const QString send = T("Tell it");
        const double bw = Kit::button_w(send, false);
        const QRectF field(r.left(), r.top(), r.width() - bw - 20, r.height());
        kit.hit("tell:field", field);
        const double room = field.width() - 44;
        if (m_tell.isEmpty()){
            kit.text(T("Tell the AI something: \"heal first\", \"go left\"..."), r.left() + 22, r.center().y(), 18, 500, s.dim, Qt::AlignLeft, room);
        }else{
            //  (The end of a long one: that is where one types.)
            const QFont font = ui_font(18, 600);
            QString shown = m_tell;
            while (shown.size() > 1 && text_width(font, shown) > room){
                shown.remove(0, std::max<qsizetype>(1, shown.size() / 24));
            }
            const double w = text_width(font, shown);
            kit.text(shown, r.left() + 22, r.center().y(), 18, 600, s.tx);
            kit.line(r.left() + 24 + w, r.center().y() - 12, r.left() + 24 + w, r.center().y() + 12, NEW_AI, 2);
        }
        kit.button("tell:send", send, QRectF(r.right() - bw - 8, r.top() + 8, bw, 46), Press::AI, QString(), !m_tell.trimmed().isEmpty());
        const QString status = QString::fromStdString(ClaudePlays::tell_ai_status());
        kit.text(status, r.left() + 22, r.bottom() + 20, 15, 500, s.mut, Qt::AlignLeft, r.width() - 44);

        //  What it may not do.
        const QRectF low(LOW.left(), r.bottom() + 40, LOW.width(), LOW.bottom() - r.bottom() - 40);
        kit.box(low, 20, s.panel);
        kit.icon("lock", low.left() + 32, low.top() + 28, 19, s.tx, 2.2);
        kit.text(T("The AI may never"), low.left() + 50, low.top() + 28, 17, 600, s.tx);
        if (m_ai_never.isEmpty()){
            kit.text(T("Nothing is forbidden here: it is in the options of the program."), low.left() + 24, low.top() + 66, 15, 500, s.mut, Qt::AlignLeft, low.width() - 48);
            return;
        }
        double x = low.left() + 22;
        double y = low.top() + 48;
        const QFont font = ui_font(15, 500);
        for (const QString& words : m_ai_never){
            const double w = text_width(font, words) + 28;
            if (x + w > low.right() - 18){
                x = low.left() + 22;
                y += 40;
                if (y + 34 > low.bottom()){
                    break;
                }
            }
            kit.box(QRectF(x, y, w, 34), 11, s.ctl);
            kit.text(words, x + w / 2, y + 17, 15, 500, s.tx, Qt::AlignHCenter);
            x += w + 9;
        }
    }

    //  What it thinks and presses, and what that costs. Returns where the rest
    //  of the panel goes on.
    double paint_ai(Kit& kit, const QRectF& body){
        const Skin& s = kit.s;
        double y = body.top() + 2;
        if (!m_ai_goal.isEmpty()){
            kit.text(T("Goal"), body.left(), y + 9, 14, 500, s.mut);
            y = kit.para(m_ai_goal, body.left(), y + 20, body.width(), 19, s.tx, 25, 2, 600) + 10;
        }
        {
            const bool asks = !m_ai.question.empty();
            const QString said = QString::fromStdString(asks ? m_ai.question : m_ai.said).simplified();
            const QString words = said.isEmpty() ? T("It looks at the game first.") : said;
            const QFont font = ui_font(17, 500);
            const int lines = std::clamp((int)wrap_text(font, words, body.width() - 32).size(), 2, 6);
            const QRectF r(body.left(), y, body.width(), 46 + lines * 23 + 10);
            QColor fill = NEW_AI;
            fill.setAlphaF(s.dark ? 0.13f : 0.12f);
            kit.box(r, 16, fill);
            kit.text(asks ? T("Asks you something") : m_ai.thinking ? T("Thinking") : T("Says"), r.left() + 16, r.top() + 23, 15, 600, NEW_AI);
            kit.para(words, r.left() + 16, r.top() + 38, r.width() - 32, 17, s.tx, 23, 6, 500);
            y = r.bottom() + 14;
        }
        if (!m_ai.tool.empty()){
            kit.text(ai_act_words(), body.left(), y + 8, 15, 500, s.mut, Qt::AlignLeft, body.width());
            y += 22;
            if (!m_ai.buttons.empty()){
                double x = body.left();
                const QFont font = ui_font(15, 600);
                for (size_t c = 0; c < m_ai.buttons.size(); c++){
                    const QString name = QString::fromStdString(m_ai.buttons[c]);
                    const double w = std::max(40.0, text_width(font, name) + 24);
                    if (x + w > body.right() - (c + 1 < m_ai.buttons.size() ? 30 : 0)){
                        kit.text(QString(QChar(0x2026)), x + 4, y + 18, 17, 600, s.mut);
                        break;
                    }
                    kit.box(QRectF(x, y, w, 36), 11, s.ctl);
                    kit.text(name, x + w / 2, y + 18, 15, 600, s.tx, Qt::AlignHCenter);
                    x += w + 8;
                }
                y += 48;
            }else{
                y += 4;
            }
        }
        //  What it costs.
        const auto money = [](double usd){
            return "$" + QString::number(usd, 'f', 2);
        };
        if (!m_ai.external){
            const QString cost = m_ai.cost_known ? money(m_ai.cost_usd) : T("not known");
            kit.text(T("Cost of this game"), body.left(), y + 12, 15, 500, s.mut, Qt::AlignLeft, 200);
            const QString most = m_ai_most > 0 ? T("of %1").arg(money(m_ai_most)) : QString();
            const double mw = most.isEmpty() ? 0 : text_width(ui_font(15, 500), most) + 8;
            kit.text(most, body.right(), y + 12, 15, 500, s.mut, Qt::AlignRight);
            kit.head(cost, body.right() - mw, y + 11, 24, s.tx, 0, Qt::AlignRight);
            y += 28;
            if (m_ai_most > 0 && m_ai.cost_known){
                kit.bar(QRectF(body.left(), y, body.width(), 8), m_ai.cost_usd / m_ai_most, NEW_AI);
                y += 18;
            }
        }
        QString under = T("%1 actions").arg((qulonglong)m_ai.actions);
        if (m_ai_day > 0){
            under += "  ·  " + (m_ai_day_most > 0 ? T("today %1 of %2").arg(money(m_ai_day), money(m_ai_day_most)) : T("today %1").arg(money(m_ai_day)));
        }
        kit.text(under, body.left(), y + 9, 14, 500, s.dim, Qt::AlignLeft, body.width());
        y += 28;
        kit.line(body.left(), y, body.right(), y, s.line);
        return y + 12;
    }

    void paint_low(Canvas& canvas, Kit& kit){
        if (ai_here()){
            paint_tell(kit);
            return;
        }
        if (story_here() && m_low != "lanes"){
            paint_route(kit);
            return;
        }
        kit.box(LOW, 20, kit.s.panel);
        const OnLight day(!kit.s.dark);
        kit.p.save();
        //  (The timeline draws in the measures of the Canvas.)
        kit.p.translate(-SIDE_W, 0);
        kit.p.scale(1.0 / KIT, 1.0 / KIT);
        paint_lanes(canvas, kit.p, 1.0, false);
        kit.p.restore();
    }

    //  Where a badge has its place on the way of the story.
    QPointF badge_place(size_t index, size_t count) const{
        const double step = (LOW.width() - 56) / (double)std::max<size_t>(1, count);
        return QPointF(LOW.left() + 28 + step * ((double)index + 1.0) - 16, LOW.top() + 104);
    }
    //  A badge is won: it is shown large over the game, and goes to its place.
    void paint_won(Kit& kit){
        if (m_won_time < 0 || m_won >= m_story.badges.size()){
            return;
        }
        const double t = m_won_time;
        const bool route = story_here() && m_low != "lanes";
        const double in = clamp01(t / 0.45);
        const double go = eio(clamp01((t - WON_GOES) / (WON_LANDS - WON_GOES)));
        const double stays = 1.0 - go;
        kit.p.save();
        kit.box(STAGE, 18, QColor(0, 0, 0, (int)(150 * in * stays)));
        //  In a little too large, as something that is put down.
        const double back = 1.0 + 2.7 * std::pow(in - 1.0, 3) + 1.7 * std::pow(in - 1.0, 2);
        const QPointF from(STAGE.center().x(), STAGE.center().y() - 30);
        const QPointF to = route ? badge_place(m_won, m_story.badges.size()) : from;
        const QPointF at = from + (to - from) * go - QPointF(0, 60 * std::sin(go * 3.14159265));
        const double radius = std::max(1.0, 78 * back) * stays + 17 * go;
        if (!route){
            kit.p.setOpacity(stays);
        }
        kit.badge(at, radius, true);
        kit.p.setOpacity(clamp01((t - 0.25) / 0.3) * clamp01(1.0 - go * 3));
        kit.text(T("Won: %1").arg(QString::fromStdString(m_story.badges[m_won])), from.x(), from.y() + 128, 30, 600, Qt::white, Qt::AlignHCenter, STAGE.width() - 60);
        kit.p.restore();
    }

    //  The way of a story: its badges, and where it is now.
    void paint_route(Kit& kit){
        const Skin& s = kit.s;
        const StoryProgress& story = m_story;
        kit.box(LOW, 20, s.panel);
        const double x0 = LOW.left() + 28;
        const double x1 = LOW.right() - 28;
        kit.text(T(story.part.c_str()), x0, LOW.top() + 32, 20, 600, s.tx, Qt::AlignLeft, 560);
        kit.text(T("Part %1 of %2").arg((qulonglong)story.part_number).arg((qulonglong)story.part_count), x1, LOW.top() + 32, 16, 500, s.mut, Qt::AlignRight);
        if (m_run == RunState::RUNNING){
            kit.text(TimeLeft::line(TimeLeft::now(), QDateTime::currentMSecsSinceEpoch()), x0, LOW.top() + 60, 15, 500, s.mut, Qt::AlignLeft, x1 - x0);
        }
        const size_t count = story.badges.size();
        const double y = LOW.top() + 104;
        const double part = clamp01((double)(story.part_number > 0 ? story.part_number - 1 : 0) / (double)story.part_count);
        if (count > 0){
            const double step = (x1 - x0) / (double)count;
            //  With many of them (18 in Scarlet and Violet) there is no room for a
            //  name each: only the one that comes next has it then.
            const bool names = step >= 80;
            size_t had = badges_had_count(story);
            const double at = x0 + step * std::min((double)count, (double)had + 0.5);
            kit.line(x0, y, x1, y, s.ctl, 7);
            kit.line(x0, y, at, y, NEW_BLUE, 7);
            for (size_t c = 0; c < count; c++){
                const QPointF center = badge_place(c, count);
                //  (One that is on its way there is not there yet.)
                const bool got = c < story.badges_had.size() && story.badges_had[c] && !(m_won_time >= 0 && c == m_won);
                kit.badge(center, 17, got);
                if (names){
                    QString name = QString::fromStdString(story.badges[c]);
                    name.remove(" Badge");
                    kit.text(name, center.x(), y + 34, 13, 500, got ? s.tx : s.dim, Qt::AlignHCenter, step - 8);
                }
            }
            if (!names && had < count){
                const QString next = T("Next: %1").arg(QString::fromStdString(story.badges[had]));
                const double half = text_width(ui_font(15, 500), next) / 2;
                kit.text(next, std::clamp(badge_place(had, count).x(), x0 + half, std::max(x0 + half, x1 - half)), y + 36, 15, 500, s.tx, Qt::AlignHCenter);
            }
            kit.p.setPen(QPen(kit.s.panel, 3));
            kit.p.setBrush(NEW_BLUE);
            kit.p.drawEllipse(QPointF(at, y), 9, 9);
        }else{
            kit.bar(QRectF(x0, y - 6, x1 - x0, 12), part, NEW_BLUE);
        }
        const double low = LOW.bottom() - 34;
        QString doing = QString::fromStdString(story.doing);
        if (story.step_count > 0){
            doing = T("Step %1 of %2").arg((qulonglong)story.step).arg((qulonglong)story.step_count) + (doing.isEmpty() ? QString() : ": " + doing);
        }
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(NEW_OK);
        kit.p.drawEllipse(QPointF(x0 + 5, low), 5, 5);
        kit.text(doing, x0 + 20, low, 16, 500, s.tx, Qt::AlignLeft, 540);
        if (!story.saved_at.empty() || story.saved_when > 0){
            const QString saved = story.saved_when > 0
                ? T("Saved at %1").arg(QDateTime::fromMSecsSinceEpoch(story.saved_when).toString("HH:mm"))
                : T("Saved: %1").arg(QString::fromStdString(story.saved_at));
            kit.text(saved, x1, low, 15, 500, s.mut, Qt::AlignRight, 230);
        }
    }

    void paint_side_panel(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        kit.box(SIDE, 20, s.panel);
        //  (The three words share the room.)
        const QString names[3] = {T("What happens"), T("Log"), T("Options")};
        double x = SIDE.left() + 10;
        const double total = text_width(ui_font(16, 600), names[0]) + text_width(ui_font(16, 600), names[1]) + text_width(ui_font(16, 600), names[2]);
        const double pad = std::max(8.0, (SIDE.width() - 20 - total) / 6);
        for (int c = 0; c < 3; c++){
            const double w = text_width(ui_font(16, 600), names[c]) + 2 * pad;
            const QRectF r(x, SIDE.top() + 10, w, 40);
            const QString id = "tab:" + QString::number(c);
            const bool over = kit.hit(id, r);
            if (c == m_tab || over){
                kit.box(r, 11, c == m_tab ? s.ctl : with_alpha(s.ctl, 0.45));
            }
            kit.text(names[c], r.center().x(), r.center().y(), 16, 600, c == m_tab ? s.tx : s.mut, Qt::AlignHCenter);
            kit.focus(id, r, 11);
            x += w;
        }
        const QRectF body(SIDE.left() + 18, SIDE.top() + 64, SIDE.width() - 36, SIDE.height() - 64 - 70);
        if (m_tab == 1){
            paint_log_new(canvas, kit, body);
        }else if (m_tab == 2){
            paint_options_text(kit, body);
        }else{
            paint_events(kit, body);
        }
        const double by = SIDE.bottom() - 58;
        const QString copy = T("Copy for AI");
        kit.button("copy-claude", copy, QRectF(SIDE.left() + 12, by, SIDE.width() - 24, 46), Press::AI, "copy");
    }

    //  How long it still takes: the number large, or why there is none.
    double paint_time_left(Kit& kit, const QRectF& body, double y){
        const Skin& s = kit.s;
        //  (The way of a story says it under the picture.)
        if (m_run != RunState::RUNNING || !running_here() || (story_here() && m_low != "lanes" && !ai_here())){
            return y;
        }
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const TimeLeft::Estimate left = TimeLeft::now();
        const std::vector<std::pair<QString, QString>> numbers = TimeLeft::numbers(left, now);
        if (numbers.empty() || ai_here()){
            return kit.para(TimeLeft::line(left, now), body.left(), y, body.width(), 15, s.mut, 20, 2) + 8;
        }
        for (const auto& [number, words] : numbers){
            const QRectF r(body.left(), y, body.width(), 50);
            kit.box(r, 12, s.dark ? QColor(0x22, 0x25, 0x2c) : QColor(0xee, 0xf1, 0xf5));
            const double w = kit.head(number, r.left() + 12, r.center().y(), 28, s.tx);
            kit.text(words, r.left() + 20 + w, r.center().y() + 1, 14, 500, s.mut, Qt::AlignLeft, r.width() - w - 28);
            y += 58;
        }
        return y;
    }

    void paint_events(Kit& kit, const QRectF& body){
        const Skin& s = kit.s;
        double y = paint_time_left(kit, body, body.top());
        if (ai_here()){
            y = paint_ai(kit, QRectF(body.left(), y, body.width(), body.bottom() - y));
            paint_event_list(kit, body, y);
            return;
        }
        //  The numbers of this run.
        size_t shown = 0;
        for (const auto& [name, count] : m_counters){
            if (shown >= 6){
                break;
            }
            const double w = (body.width() - 10) / 2;
            const QRectF r(body.left() + (double)(shown % 2) * (w + 10), y + (double)(shown / 2) * 58, w, 50);
            kit.box(r, 12, s.dark ? QColor(0x22, 0x25, 0x2c) : QColor(0xee, 0xf1, 0xf5));
            const double nw = kit.head(QString::number((qulonglong)count), r.left() + 12, r.center().y(), 28, s.tx);
            kit.text(T(name.c_str()), r.left() + 20 + nw, r.center().y() + 1, 14, 500, s.mut, Qt::AlignLeft, w - nw - 28);
            shown++;
        }
        if (shown > 0){
            y += (double)((shown + 1) / 2) * 58 + 8;
        }
        const QString failing = resets_text();
        if (!failing.isEmpty()){
            y = kit.para(failing, body.left(), y, body.width(), 15, NEW_WARN, 21, 2) + 6;
        }
        const QString doing = doing_text();
        if (!doing.isEmpty() && running_here()){
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(NEW_OK);
            kit.p.drawEllipse(QPointF(body.left() + 6, y + 13), 5, 5);
            kit.text(T("Now"), body.left() + 20, y + 13, 14, 600, NEW_OK);
            y = kit.para(doing, body.left() + 20, y + 24, body.width() - 24, 16, s.tx, 22, 3, 500) + 10;
            kit.line(body.left(), y, body.right(), y, s.line);
            y += 10;
        }
        paint_event_list(kit, body, y);
    }
    void paint_event_list(Kit& kit, const QRectF& body, double y){
        const Skin& s = kit.s;
        if (m_events.empty()){
            kit.para(running_here() ? T("What the program does comes here, the newest on top.") : T("Press Start: what the program does comes here."),
                body.left(), y + 6, body.width(), 16, s.mut, 23, 4);
            return;
        }
        for (size_t c = (size_t)std::min(m_event_offset, (int)m_events.size() - 1); c < m_events.size(); c++){
            const Event& event = m_events[m_events.size() - 1 - c];
            const QFont font = ui_font(15, 500);
            QStringList lines = wrap_text(font, event.words, body.width() - 40);
            if (lines.size() > 3){
                lines = lines.mid(0, 3);
                lines.back() += QChar(0x2026);
            }
            const double h = lines.size() * 20 + 24;
            if (y + h > body.bottom()){
                break;
            }
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(with_alpha(event.color, 0.18));
            kit.p.drawEllipse(QPointF(body.left() + 13, y + 14), 13, 13);
            kit.icon(event.icon, body.left() + 13, y + 14, 14, event.color, 2.6);
            double line_y = y;
            for (const QString& line : lines){
                kit.text(line, body.left() + 38, line_y + 10, 15, 500, s.tx);
                line_y += 20;
            }
            kit.text(QDateTime::fromMSecsSinceEpoch(event.at).toString("HH:mm") + (event.times > 1 ? QString("  ·  %1x").arg(event.times) : QString()),
                body.left() + 38, line_y + 8, 13, 500, s.dim);
            y += h;
        }
    }

    void paint_log_new(Canvas& canvas, Kit& kit, const QRectF& body){
        const Skin& s = kit.s;
        const QString names[4] = {T("All"), T("Info"), T("Warn"), T("Error")};
        double x = body.left();
        for (int c = 0; c < 4; c++){
            const double w = text_width(ui_font(14, 600), names[c]) + 24;
            const QRectF r(x, body.top(), w, 30);
            const QString id = "lvl:" + QString::number(c);
            const bool over = kit.hit(id, r);
            const QColor tint = c == 3 ? NEW_BAD : c == 2 ? NEW_WARN : s.tx;
            kit.box(r, 15, m_level == c ? s.ctl : over ? with_alpha(s.ctl, 0.5) : QColor(), s.line);
            kit.text(names[c], r.center().x(), r.center().y(), 14, 600, m_level == c ? tint : c >= 2 ? tint : s.mut, Qt::AlignHCenter);
            x += w + 6;
        }
        {
            const QRectF r(body.right() - 32, body.top() - 1, 32, 32);
            const bool over = kit.hit("app:log", r);
            kit.icon("big", r.center().x(), r.center().y(), 16, over ? s.tx : s.mut, 2.2);
            kit.focus("app:log", r, 9);
        }
        const std::vector<const LogEntry*> lines = visible_lines();
        double y = body.bottom();
        const QFont font = ui_font(13.5, 500);
        for (size_t c = (size_t)std::max(0, m_log_offset); c < lines.size(); c++){
            const LogEntry& entry = *lines[lines.size() - 1 - c];
            QStringList words = wrap_text(font, log_line_shown(entry.text).simplified(), body.width() - 58);
            if (words.size() > 3){
                words = words.mid(0, 3);
                words.back() += QChar(0x2026);
            }
            const double h = words.size() * 18 + 5;
            if (y - h < body.top() + 40){
                break;
            }
            y -= h;
            const QColor color = entry.level >= 2 ? NEW_BAD : entry.level == 1 ? NEW_WARN : s.tx;
            kit.text(QDateTime::fromMSecsSinceEpoch(entry.msec).toString("HH:mm:ss"), body.left(), y + 9, 12, 500, s.dim);
            for (int k = 0; k < (int)words.size(); k++){
                kit.text(words[k], body.left() + 58, y + 9 + k * 18, 13.5, 500, color);
            }
        }
        if (lines.empty()){
            kit.text(T("Nothing here yet."), body.left(), body.top() + 60, 15, 500, s.mut);
        }
        (void)canvas;
    }

    //  "START_SEGMENT": "Start segment".
    static QString option_name(const QString& key){
        QString name = QString(key).replace('_', ' ').toLower();
        if (!name.isEmpty()){
            name[0] = name[0].toUpper();
        }
        return name;
    }
    static QString option_shown(const QString& value){
        if (value == "true" || value == "false"){
            return value == "true" ? T("On") : T("Off");
        }
        return option_words(value);
    }
    void paint_options_text(Kit& kit, const QRectF& body){
        const Skin& s = kit.s;
        const HomeProgram* program = selected_program();
        const QString wanted = (program == nullptr ? QString() : program->name) + QString::number(m_run_started_msec);
        if (wanted != m_options_text_for && program != nullptr){
            m_options_text_for = wanted;
            m_options_lines.clear();
            if (m_request->options_text){
                m_options_lines = m_request->options_text(m_game, program->name).split('\n', Qt::SkipEmptyParts);
            }
        }
        double y = kit.para(running_here() ? T("Stop the program to change them.") : T("What it plays with. Go back to change them."),
            body.left(), body.top() + 2, body.width(), 15, s.mut, 21, 2) + 8;
        for (int c = 1; c < (int)m_options_lines.size(); c++){
            const QString line = m_options_lines[c].simplified();
            const qsizetype colon = line.indexOf(": ");
            if (y > body.bottom() - 40){
                kit.text(QString(QChar(0x2026)), body.left(), y + 10, 16, 600, s.mut);
                break;
            }
            if (colon > 0){
                kit.text(option_name(line.left(colon)), body.left(), y + 10, 14, 500, s.mut, Qt::AlignLeft, body.width());
                y = kit.para(option_shown(line.mid(colon + 2)), body.left(), y + 20, body.width(), 16, s.tx, 21, 2, 600) + 9;
            }else{
                y = kit.para(line, body.left(), y, body.width(), 15, s.tx, 20, 2, 500) + 7;
            }
        }
    }

    //  It stopped: what is wrong, and what to do about it.
    void paint_wrong(Kit& kit){
        if (!g_test_error.isEmpty()){
            m_error_card = g_test_error;
        }
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(QColor(0, 0, 0, 165));
        kit.p.drawRoundedRect(STAGE, 18, 18);
        const Skin& s = kit.s;
        const QRectF r = STAGE.adjusted(34, 14, -34, -14);
        const bool phone = phone_card();
        const QColor edge = m_resume_card || phone ? NEW_BLUE : NEW_BAD;
        kit.box(r, 20, s.panel, edge, 2);
        kit.icon(m_resume_card ? "play" : phone ? "m-phone" : "warn", r.left() + 48, r.top() + 46, phone ? 40 : 34, edge, 2.4);
        const double x = r.left() + 30;
        const double w = r.width() - 60;
        double y = r.top() + 18;
        {
            //  Which error it is stands in the title: that it is one, small above it.
            const QString above = m_resume_card || phone ? QString() : m_not_started ? T("Not started yet") : T("Stopped with an error");
            const QString title = m_resume_card ? T("Going on where it was") : help_now().title;
            const double left = r.left() + 84;
            const double room = r.right() - 30 - left;
            if (!above.isEmpty()){
                kit.text(above, left, y + 10, 15, 600, edge, Qt::AlignLeft, room);
                y += 21;
            }else if (wrap_text(ui_font(25, 700), title, room).size() == 1){
                y += 12;
            }
            y = kit.para(title, left, y, room, 25, s.tx, 32, 2, 700);
            y = std::max(y + 10, r.top() + 86);
        }
        const QString again = restart_words();
        if (!again.isEmpty()){
            y = kit.para(again, x, y, w, 16, NEW_BLUE, 22, 3, 600) + 8;
        }

        //  The error itself, small, above the buttons.
        const double by = r.bottom() - 62;
        double bottom = by - 12;
        const QString detail = m_resume_card ? m_error_card : error_detail();
        if (!detail.isEmpty()){
            const int lines = std::min<int>(2, (int)wrap_text(ui_font(13, 500), detail, w).size());
            bottom -= lines * 18;
            kit.para(detail, x, bottom, w, 13, s.dim, 18, 2);
            bottom -= 10;
        }

        kit.text(T("What can I do?"), x, y + 10, 16, 600, s.mut);
        QStringList steps = steps_now();
        if (m_not_started){
            //  (This card has no button for a report then: there is no log of a run.)
            steps.removeAll(report_step());
        }
        const QSizeF size(272, 272 / HELP_PICTURE_RATIO);
        const QRectF beside(x, y + 30, w - size.width() - 26, bottom - y - 30);
        //  (Without the picture for a text that needs all of the room.)
        const bool picture = !m_resume_card && bottom - y >= size.height() && steps_fit(steps, beside, 14);
        if (picture){
            const QRectF place(r.right() - 30 - size.width(), y, size.width(), size.height());
            paint_help_picture(kit.p, place, 1.0);
            if (help_now().in_game && !m_error_picture.isNull() && place.bottom() + 20 <= bottom){
                kit.text(T("What the console showed"), place.center().x(), place.bottom() + 12, 13, 500, s.dim, Qt::AlignHCenter, place.width());
            }
        }
        m_card_whole = draw_help_steps(
            kit.p, steps, picture ? beside : QRectF(x, y + 30, w, bottom - y - 30), {18, 17, 16, 15, 14, 13, 12},
            {s.tx, m_resume_card || phone ? NEW_BLUE : s.ctl, m_resume_card || phone ? NEW_ON_BLUE : s.tx}
        );

        double bx = x;
        auto put = [&](const QString& id, const QString& words, Press kind, const QString& icon){
            const double bw = Kit::button_w(words, !icon.isEmpty(), 17);
            kit.button(id, words, QRectF(bx, by, bw, 46), kind, icon, true, 17);
            bx += bw + 10;
        };
        if (phone){
            put("errcard:again", T("Start again"), Press::BLUE, "play");
            put("errcard:close", T("Close"), Press::EMPTY, QString());
            return;
        }
        if (m_not_started){
            //  Something to set comes first; a cable that is out needs only another start.
            const bool options = help_now().picture == HelpPicture::OPTIONS || help_now().picture == HelpPicture::LANGUAGE;
            if (options){
                put("errcard:close", T("To the options"), Press::BLUE, "gear");
            }
            put("errcard:again", T("Start again"), options ? Press::PLAIN : Press::BLUE, "play");
            if (!options){
                put("errcard:close", T("To the options"), Press::PLAIN, "gear");
            }
            return;
        }
        put("errcard:again", T("Start again"), Press::BLUE, "play");
        put("errcard:copy", T("Copy for AI"), Press::AI, "copy");
        put("errcard:report", T("Report on GitHub"), Press::PLAIN, QString());
        put("errcard:close", T("Close"), Press::EMPTY, QString());
    }

    //  ---- what happens

    struct Event{
        qint64 at = 0;
        QString icon;
        QColor color;
        QString words;
        int times = 1;
    };
    void add_event(const QString& icon, const QColor& color, const QString& words, qint64 at = 0){
        const qint64 when = at > 0 ? at : QDateTime::currentMSecsSinceEpoch();
        if (!m_events.empty() && m_events.back().words == words){
            m_events.back().times++;
            m_events.back().at = when;
            return;
        }
        Event event;
        event.at = when;
        event.icon = icon;
        event.color = color;
        event.words = words;
        m_events.push_back(event);
        while (m_events.size() > 200){
            m_events.pop_front();
        }
    }
    //  The last line that says what it does now.
    //  A line of the log as a sentence: without who wrote it, and without markup.
    static QString plain_line(const QString& text){
        static const QRegularExpression writer("^\\[[^\\]]{1,24}\\]:?\\s*");
        static const QRegularExpression markup("</?[a-z]+[^>]*>");
        QString line = text;
        line.remove(writer).remove(markup);
        return line.simplified();
    }
    QString doing_text() const{
        if (ai_here() && !m_ai.question.empty()){
            return T("The AI asks: %1").arg(QString::fromStdString(m_ai.question)).simplified();
        }
        if (ai_here() && !(m_ai.said.empty() && m_ai.tool.empty())){
            return m_ai.said.empty() ? ai_act_words() : QString::fromStdString(m_ai.said).simplified().left(160);
        }
        if (m_story.running && !m_story.doing.empty()){
            return QString::fromStdString(m_story.doing);
        }
        for (size_t c = m_log.size(); c-- > 0;){
            const LogEntry& entry = m_log[c];
            if (entry.msec < m_run_started_msec){
                break;
            }
            if (entry.level == 0 && !entry.text.startsWith("[Global]") && !entry.text.contains("Current Stats") && !entry.text.contains("Usage:")){
                return plain_line(entry.text).left(160);
            }
        }
        return QString();
    }
    virtual void look_what_happens(){
        if (m_run != m_seen_run){
            if (m_run == RunState::RUNNING && m_seen_run != RunState::STOPPING){
                add_event("play", NEW_OK, m_run_program == "AI Plays" ? T("The AI is playing") : T("%1 plays").arg(m_run_program));
                m_seen_badges.clear();
                m_seen_counters.clear();
                m_seen_part.clear();
                m_phone_asks = false;
            }else if (m_run == RunState::NONE && (m_seen_run == RunState::RUNNING || m_seen_run == RunState::STOPPING)){
                if (phone_card()){
                    add_event("m-phone", NEW_BLUE, QString(m_error_card).remove(phone_permission_advice()).simplified());
                }else if (!m_error_card.isEmpty()){
                    add_event("warn", NEW_BAD, error_in_words(m_error_card).left(200));
                }else{
                    add_event("stop", NEW_BLUE, T("%1 is done").arg(m_run_program));
                    m_look = true;
                }
            }
            m_seen_run = m_run;
        }
        //  The warnings and the errors of the log.
        std::vector<const LogEntry*> fresh;
        for (size_t c = m_log.size(); c-- > 0 && m_log[c].serial > m_event_serial;){
            fresh.push_back(&m_log[c]);
            //  (The card says it. What the log says around it, adb's words and
            //  a program that stopped with an exception, is no news here.)
            m_phone_asks |= m_log[c].msec >= m_run_started_msec && phone_waits_for_person(m_log[c].text);
        }
        for (size_t c = fresh.size(); c-- > 0;){
            const LogEntry& entry = *fresh[c];
            m_event_serial = entry.serial;
            if (entry.level >= 1 && entry.msec >= m_run_started_msec && running_here() && !m_phone_asks){
                add_event("warn", entry.level >= 2 ? NEW_BAD : NEW_WARN, plain_line(entry.text).left(220), entry.msec);
            }
        }
        look_at_ai();
        if (!running_here()){
            m_story = StoryProgress();
            return;
        }
        m_story = story_progress();
        if (m_story.running){
            if (!m_story.part.empty() && m_story.part != m_seen_part){
                m_seen_part = m_story.part;
                add_event("forward", NEW_BLUE, T("Part %1: %2").arg((qulonglong)m_story.part_number).arg(T(m_story.part.c_str())));
            }
            for (size_t c = 0; c < m_story.badges_had.size() && c < m_story.badges.size(); c++){
                if (m_story.badges_had[c] && m_seen_badges.insert(m_story.badges[c]).second && m_seen_story){
                    add_event("star", NEW_WARN, T("Won: %1").arg(QString::fromStdString(m_story.badges[c])));
                    m_won = c;
                    m_won_time = 0;
                }
            }
            if (m_story.saved_when > 0 && m_story.saved_when != m_seen_saved){
                m_seen_saved = m_story.saved_when;
                add_event("ok", NEW_OK, T("The game is saved"), m_story.saved_when);
            }
            m_seen_story = true;
        }else{
            m_seen_story = false;
        }
        for (const auto& [name, count] : m_counters){
            const auto before = m_seen_counters.find(name);
            const uint64_t was = before == m_seen_counters.end() ? 0 : before->second;
            const QString shown = QString::fromStdString(name);
            if (count > was && shown.contains("shin", Qt::CaseInsensitive)){
                add_event("star", NEW_WARN, T("A shiny! That makes %1").arg((qulonglong)count));
            }
        }
        m_seen_counters = m_counters;
    }

    //  ---- a picture of the game, as large as the card gives it

    void step_shot(){
        if (!m_shot_wanted){
            return;
        }
        set_width();
        const QImage& image = m_input.picture();
        const int full = std::min(1920, m_input.picture_size().width());
        const bool late = m_shot_clock.isValid() && m_shot_clock.elapsed() > 1500;
        if (image.isNull() || (image.width() < full && !late)){
            return;
        }
        m_shot_wanted = false;
        const QString folder = QDir(m_canvas->app_folder().isEmpty() ? QDir::currentPath() : m_canvas->app_folder()).filePath("Screenshots");
        const QString path = QDir(folder).filePath(
            QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss") + " " + short_game_name(m_game_name).remove(QRegularExpression("[^\\w\\- ]")).left(40) + ".png"
        );
        if (m_canvas->test_mode() || (QDir().mkpath(folder) && image.save(path))){
            toast(T("Kept in the folder Screenshots."));
        }else{
            toast(T("Could not save the file."));
        }
    }

    bool m_look = false;                //  the large picture, though nothing runs
    bool m_away_now = false;            //  another room is shown; this one goes on
    int m_tab = 0;
    QString m_low;
    Smooth m_two;                       //  the list, how far it is scrolled
    double m_two_most = 0;
    int m_seen_selected = -1;
    double m_options_top = 400;
    QString m_sheet;
    bool m_sheet_dark = true;

    std::deque<Event> m_events;
    int m_event_offset = 0;
    double m_events_wait = 0;
    quint64 m_event_serial = 0;
    RunState m_seen_run = RunState::NONE;
    StoryProgress m_story;
    ClaudePlays::AiNow m_ai;
    std::string m_ai_said;              //  what it says now, for the list once it says something else
    QString m_ai_options_for;
    QString m_ai_goal;
    QStringList m_ai_never;
    double m_ai_most = 0;
    double m_ai_day = 0;
    double m_ai_day_most = 0;
    QString m_tell;                     //  what is typed for the AI
    std::string m_seen_part;
    bool m_phone_asks = false;      //  This run stopped as the phone does not let this computer in.
    std::set<std::string> m_seen_badges;
    std::map<std::string, uint64_t> m_seen_counters;
    int64_t m_seen_saved = 0;
    bool m_seen_story = false;
    static constexpr double WON_GOES = 1.7;     //  in seconds: a badge that is won goes to its place,
    static constexpr double WON_LANDS = 2.5;    //  and is there
    size_t m_won = 0;
    double m_won_time = -1;             //  since it was won, -1 when none is shown
    QString m_options_text_for;
    QStringList m_options_lines;
    bool m_shot_wanted = false;
    QElapsedTimer m_shot_clock;
};



//  ---------------------------------------------------------------------
//  Together: the stream with its viewers, who plays along, and link trade
//  ---------------------------------------------------------------------

//  What the head of both rooms shows: the name, and which of the two it is.
double together_head(Kit& kit, bool trade){
    const double w = kit.title(T("Together"));
    return kit.segment({{"to-stream", T("Stream and co-op")}, {"to-trade", T("Link trade")}}, trade ? "to-trade" : "to-stream", 36 + w + 28, 30);
}

//  What was worth a marker or a clip in this stream, with the picture of the
//  game at that moment. Kept for as long as the program runs, also while
//  another room is shown.
struct StreamMoment{
    int64_t when = 0;
    QString what;
    QString clip;                       //  the address of the clip, empty for a marker alone
    int seconds = 0;                    //  of that clip
    bool idea = false;                  //  an idea of the chat
    QImage picture;
};
class StreamMoments{
public:
    static StreamMoments& instance(){
        static StreamMoments moments;
        return moments;
    }
    const std::vector<StreamMoment>& all() const{
        return m_all;
    }
    size_t count(bool ideas) const{
        size_t out = 0;
        for (const StreamMoment& moment : m_all){
            out += (ideas ? moment.idea : !moment.clip.isEmpty()) ? 1 : 0;
        }
        return out;
    }
    void set(std::vector<StreamMoment> all){
        m_all = std::move(all);
    }
    template <typename Picture>
    void look(double dt, Picture&& picture){
        m_wait += dt;
        if (m_wait < 0.5){
            return;
        }
        m_wait = 0;
        const uint64_t version = Twitch::twitch_debug().version();
        if (version == m_version){
            return;
        }
        m_version = version;
        int64_t last = m_last;
        for (const Twitch::DebugLine& line : Twitch::twitch_debug().lines()){
            if (line.time_ms <= m_last){
                continue;
            }
            last = std::max(last, line.time_ms);
            if (!line.problem){
                add(line.time_ms, QString::fromStdString(line.text), picture);
            }
        }
        m_last = last;
    }
    //  The two lines the stream writes: "Stream marker: Boulder Badge won!." and
    //  "Clip of Boulder Badge won! (30 s): https://clips.twitch.tv/...".
    template <typename Picture>
    void add(int64_t when, const QString& line, Picture&& picture){
        static const QRegularExpression marker("^Stream marker: (.+)\\.$");
        static const QRegularExpression clip("^Clip of (.+) \\((\\d+) s\\): (https://clips\\.twitch\\.tv/[\\w-]+)$");
        StreamMoment moment;
        moment.when = when;
        QRegularExpressionMatch match = marker.match(line);
        if (!match.hasMatch()){
            match = clip.match(line);
            if (!match.hasMatch()){
                return;
            }
            moment.seconds = match.captured(2).toInt();
            moment.clip = match.captured(3);
        }
        moment.what = match.captured(1).trimmed();
        if (moment.what.startsWith("Detour: ")){
            moment.what = moment.what.mid(8).trimmed();
            moment.idea = true;
        }
        //  The clip of a marker comes just after it: one moment.
        for (size_t c = m_all.size(); c-- > 0 && when - m_all[c].when < 180000;){
            if (m_all[c].what == moment.what && m_all[c].clip.isEmpty() && !moment.clip.isEmpty()){
                m_all[c].clip = moment.clip;
                m_all[c].seconds = moment.seconds;
                return;
            }
        }
        const QImage now = picture();
        if (!now.isNull()){
            moment.picture = now.scaled(376, 250, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        }
        m_all.push_back(std::move(moment));
        if (m_all.size() > 40){
            m_all.erase(m_all.begin());
        }
    }

private:
    std::vector<StreamMoment> m_all;
    double m_wait = 0;
    uint64_t m_version = 0;
    int64_t m_last = 0;
};
//  What the viewers see of the game now: of this window, or else of the first
//  console that plays.
QImage stream_picture(Canvas& canvas){
    QImage picture = canvas.player_picture();
    if (picture.isNull()){
        const std::vector<InstanceInfo>& all = canvas.installations();
        for (size_t c = 0; c < all.size(); c++){
            if (plays_now(all[c]) && !canvas.installation_picture(c).isNull()){
                return canvas.installation_picture(c).toImage();
            }
        }
    }
    return picture;
}

//  The stream the way the viewers see it, with what they may do next to it.
//  Everything here is the real thing: the chat is read from Twitch without an
//  account, the vote and the detour come from the running program, Blob says
//  what the commentary says, and the switches are those of the panel Twitch.
class TogetherRoom : public Room{
public:
    explicit TogetherRoom(Canvas& canvas)
        : m_test(canvas.test_mode())
    {
        const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        m_channel = QString::fromStdString((std::string)settings.CHANNEL).trimmed();
        if (!m_test && !m_channel.isEmpty()){
            m_reader.start(m_channel.toStdString());
        }
        look();
    }
    ~TogetherRoom(){
        m_reader.stop();
    }

    virtual const char* name() const override{
        return "together";
    }
    virtual const char* arm() const override{
        return "together";
    }
    virtual QString first_focus() const override{
        return "app:stream";
    }
    virtual bool calm(double t) const override{
        return t > 0.6 && m_line.text.empty();
    }
    virtual double calm_interval() const override{
        return 0.2;
    }
    virtual void step(double dt) override{
        Room::step(dt);
        m_wait += dt;
        if (m_wait >= 0.5){
            m_wait = 0;
            look();
        }
        m_said = m_test || Commentary::line_now(m_line, now_ms());
        if (!m_said){
            m_line = Commentary::Line();
        }
        m_copied = std::max(0.0, m_copied - dt);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        auto flip = [&](BooleanCheckBoxOption& option){
            if (!m_test){
                option = !(bool)option;
                Twitch::save_global_twitch_settings();
            }
        };
        if (id == "to-trade"){
            canvas.go_room("trade");
        }else if (id.startsWith("side:")){
            m_side = id.mid(5);
        }else if (id == "chat-detours"){
            flip(settings.CHAT_DETOURS);
        }else if (id == "chat-predict"){
            flip(settings.COMMENTARY_PREDICTIONS);
        }else if (id == "chat-blob"){
            //  Blob talks and answers, or neither.
            const bool on = (bool)settings.COMMENTARY && (bool)settings.COMMENTARY_ANSWER;
            if (!m_test){
                if (!on){
                    settings.COMMENTARY = true;
                }
                settings.COMMENTARY_ANSWER = !on;
                Twitch::save_global_twitch_settings();
            }
        }else if (id == "chat-clips"){
            flip(settings.CLIPS);
        }else if (id == "chat-join" || id == "invite"){
            //  Who may play along is chosen in the panel Co-op.
            if (canvas.app().player2){
                canvas.app().player2();
            }
        }else if (id == "copy-link"){
            const std::string link = RemotePlay::invitation_link();
            if (!link.empty()){
                QGuiApplication::clipboard()->setText(QString::fromStdString(link));
                m_copied = 2.5;
            }
        }else if (id == "all-twitch"){
            if (canvas.app().twitch){
                canvas.app().twitch();
            }
        }else if (id == "all-discord"){
            if (canvas.app().discord){
                canvas.app().discord();
            }
        }else if (id == "news-discord"){
            if (!(canvas.app().discord_switch && canvas.app().discord_switch()) && canvas.app().discord){
                canvas.app().discord();
            }
        }else if (id == "to-runs"){
            canvas.go_room("runs");
        }else if (id.startsWith("clip:")){
            if (!m_test){
                QDesktopServices::openUrl(QUrl(id.mid(5)));
            }
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_room("now");
    }
    virtual QString state() const override{
        return "side=" + m_side + ";chat=" + QString::number(m_lines.size()) + ";said=" + QString::number(m_said);
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        together_head(kit, false);
        paint_stream(canvas, kit);
        paint_moments(kit);
        paint_side_panel(canvas, kit);
    }

private:
    static int64_t now_ms(){
        return QDateTime::currentMSecsSinceEpoch();
    }
    void look(){
        m_live = DirectStream::status();
        m_overlay_on = DirectStream::overlay_status(m_overlay);
        m_story = story_progress();
        if (!m_story.running){
            m_story = last_story_progress();
        }
        DirectStream::read_coop_status(m_coop);
        uint64_t serial = m_reader.serial();
        if (serial != m_serial || m_test){
            m_lines = m_reader.lines(serial);
            m_serial = serial;
        }
        look_at_line();
        if (m_test){
            sample();
        }
    }
    //  What the commentary says also tells when the chat may predict, and who
    //  comes in with viewers.
    void look_at_line(){
        const int64_t now = now_ms();
        if (!m_line.text.empty() && m_line.serial != m_line_seen){
            m_line_seen = m_line.serial;
            if (m_line.event == Commentary::Event::PREDICTION_OPEN){
                m_predict = QString::fromStdString(m_line.text);
                m_predict_until = m_line.when + PREDICT_MS;
                m_predict_after = m_lines.empty() ? std::string() : m_lines.back().id;
            }else if (m_line.event == Commentary::Event::PREDICTION_RESULT){
                m_predict = QString::fromStdString(m_line.text);
                m_predict_until = 0;
                m_result_until = now + 20000;
            }else if (m_line.event == Commentary::Event::RAID){
                m_raid = QString::fromStdString(m_line.text);
                m_raid_until = now + 15000;
            }
        }
        //  Each viewer has one guess: the last one counts.
        if (m_predict_until <= now){
            return;
        }
        size_t from = 0;
        for (size_t c = m_lines.size(); c-- > 0;){
            if (!m_predict_after.empty() && m_lines[c].id == m_predict_after){
                from = c + 1;
                break;
            }
        }
        std::map<std::string, bool> guesses;
        for (size_t c = from; c < m_lines.size(); c++){
            const QString words = m_lines[c].text.simplified().toLower();
            if (words.startsWith("!bet w") || words.startsWith("!bet y")){
                guesses[m_lines[c].login] = true;
            }else if (words.startsWith("!bet l") || words.startsWith("!bet n")){
                guesses[m_lines[c].login] = false;
            }
        }
        m_wins = 0;
        for (const auto& guess : guesses){
            m_wins += guess.second ? 1 : 0;
        }
        m_losses = guesses.size() - m_wins;
    }
    bool predicting() const{
        const int64_t now = now_ms();
        return !m_predict.isEmpty() && (m_predict_until > now || m_result_until > now);
    }
    //  For the pictures of the self-check: a stream with viewers.
    void sample(){
        m_channel = "aiplaysall";
        m_live = DirectStream::Status();
        m_live.state = DirectStream::State::LIVE;
        m_live.live_ms = 3753000;
        m_live.fps = 30;
        m_live.kbps = 3000;
        m_live.picture = m_live.sound = true;
        m_lines.clear();
        const std::vector<std::array<const char*, 3>> chat{
            {"mika", "#8fc7ff", "badge 1, nice!"}, {"tess", "#a5e0a0", "!detour catch a Pikachu"}, {"jip", "#e5a5d6", "!1"},
            {"sem", "#ffd98a", "!2"}, {"mika", "#8fc7ff", "!1"}, {"eva", "#7fe0d0", "!blob is Misty hard?"}, {"lars", "#b8b3ff", "!1"},
        };
        for (const auto& [who, color, words] : chat){
            DirectStream::ChatLine line;
            line.login = who;
            line.name = who;
            line.text = words;
            line.color = QColor(color);
            m_lines.push_back(line);
        }
        m_overlay_on = true;
        m_overlay = Twitch::StreamStatus();
        m_overlay.phase = Twitch::Phase::DEVIATION;
        m_overlay.deviation = "catch a Pikachu";
        StreamMoments& moments = StreamMoments::instance();
        if (moments.all().empty()){
            moments.add(now_ms() - 5400000, "Stream marker: Boulder Badge won!.", []{ return game_picture("Pokemon Emerald").toImage(); });
            moments.add(now_ms() - 5390000, "Clip of Boulder Badge won! (30 s): https://clips.twitch.tv/Sample-1", []{ return QImage(); });
            moments.add(now_ms() - 1500000, "Stream marker: Detour: catch a Pikachu.", []{ return game_picture("Pokemon FireRed and LeafGreen").toImage(); });
        }
        m_overlay.deviation_by = "tess";
        m_overlay.remaining_ms = 556000;
        m_line = Commentary::Line();
        m_line.text = "@eva Misty has water. Ivysaur drinks water.";
        m_line.when = now_ms() - 1000;
        if (m_side == "players"){
            m_overlay.phase = Twitch::Phase::AUTO_PLAY;
            m_predict = "Will the AI beat Misty? Type !bet win or !bet lose.";
            m_predict_until = now_ms() + 94000;
            m_wins = 5;
            m_losses = 2;
        }else if (m_side == "news"){
            m_raid = "kai is here with 42 viewers. Welcome!";
            m_raid_until = now_ms() + 5000;
        }
    }

    static bool is_live(const DirectStream::Status& live){
        return live.state == DirectStream::State::LIVE || live.state == DirectStream::State::RECONNECTING;
    }

    //  ---- the stream itself

    void paint_stream(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        const QRectF all(36, 100, 836, 470);
        const QRectF game(36, 100, 600, 400);
        const QRectF band(36, 500, 600, 70);
        const QRectF column(636, 100, 200 + 36, 470);
        QPainterPath round;
        round.addRoundedRect(all, 18, 18);
        kit.p.save();
        kit.p.setClipPath(round, Qt::IntersectClip);
        kit.p.fillRect(all, QColor(0x0b, 0x0c, 0x0f));
        //  The game.
        const QImage picture = stream_picture(canvas);
        if (!picture.isNull()){
            kit.live_picture(picture, game, 0);
        }else{
            kit.icon("live", game.center().x(), game.center().y() - 34, 54, QColor(255, 255, 255, 120), 2);
            kit.text(T("Start a game: your viewers see it here."), game.center().x(), game.center().y() + 26, 19, 600, QColor(255, 255, 255, 210), Qt::AlignHCenter, 540);
        }
        //  Blob, and what it says.
        kit.p.fillRect(band, QColor(0x10, 0x12, 0x16));
        paint_blob(kit, band);
        //  The chat, with the card on top of it.
        kit.p.fillRect(column, QColor(0x17, 0x19, 0x1e));
        const double card_bottom = paint_card(kit, QRectF(column.left() + 10, column.top() + 10, column.width() - 20, 156));
        paint_chat(kit, QRectF(column.left() + 14, card_bottom + 12, column.width() - 26, column.bottom() - card_bottom - 22));
        kit.p.restore();
        //  Live or not.
        const bool live = is_live(m_live);
        const InstanceInfo* other = live ? nullptr : canvas.live_elsewhere();
        QString words = live ? T("Live %1").arg(short_time(m_live.live_ms)) : m_live.state == DirectStream::State::STARTING ? T("Starting...")
            : other != nullptr ? T("Live on %1").arg(instance_name_text(*other)) : T("Not live yet");
        const double w = text_width(ui_font(15, 600), words) + 24;
        const QRectF pill(game.right() - w - 12, game.top() + 12, w, 30);
        kit.box(pill, 9, live ? NEW_LIVE : QColor(0x2a, 0x2e, 0x36));
        kit.text(words, pill.center().x(), pill.center().y(), 15, 600, Qt::white, Qt::AlignHCenter);
        (void)s;
    }

    void paint_blob(Kit& kit, const QRectF& band){
        Twitch::CommentaryAvatar chosen = Twitch::global_twitch_settings().COMMENTARY_AVATAR;
        const bool on = m_test || ((bool)Twitch::global_twitch_settings().COMMENTARY && chosen != Twitch::CommentaryAvatar::OFF);
        double x = band.left() + 20;
        if (on){
            const int64_t now = now_ms();
            const bool line = !m_line.text.empty();
            Avatar::Idle idle = Avatar::Idle::NONE;
            if (m_overlay_on){
                idle = m_overlay.phase == Twitch::Phase::VOTING ? Avatar::Idle::VOTING
                    : m_overlay.phase == Twitch::Phase::DEVIATION ? Avatar::Idle::DETOUR : Avatar::Idle::NONE;
            }
            const Avatar::Pose pose = Avatar::pose_at(
                now, line, m_line.event, line ? now - m_line.when : 0, m_line.text.size(), Commentary::voice_level(now), idle
            );
            const Avatar::Style style = chosen == Twitch::CommentaryAvatar::ROBOT ? Avatar::Style::ROBOT
                : chosen == Twitch::CommentaryAvatar::CONTROLLER ? Avatar::Style::CONTROLLER : Avatar::Style::BLOB;
            if (m_blob.isNull() || !(pose == m_pose) || style != m_style){
                m_pose = pose;
                m_style = style;
                m_blob = Avatar::draw(style, pose.mood, pose.mouth, pose.blink, 220, pose.look);
            }
            const double size = 92 * pose.grow;
            kit.p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            kit.p.drawImage(QRectF(band.left() + 12 + 46 - size / 2, band.bottom() - 4 - size, size, size), m_blob);
            x = band.left() + 116;
        }
        const double room = band.right() - 14 - x;
        if (!m_line.text.empty()){
            const QFont font = ui_font(17.5, 600);
            QStringList lines = wrap_text(font, QString::fromStdString(m_line.text), room);
            if (lines.size() > 2){
                lines = lines.mid(0, 2);
                lines.back() += QChar(0x2026);
            }
            double y = band.center().y() - (lines.size() - 1) * 12;
            for (const QString& line : lines){
                kit.text(line, x, y, 17.5, 600, Qt::white);
                y += 24;
            }
        }else{
            kit.text(on ? T("Blob tells your viewers what happens.") : T("The commentary is off."), x, band.center().y(), 16, 500, QColor(0xa2, 0xa8, 0xb3), Qt::AlignLeft, room);
        }
    }

    //  The card above the chat: the vote, the idea that is played, or the story.
    double paint_card(Kit& kit, const QRectF& r){
        const QColor soft(0xa2, 0xa8, 0xb3);
        QColor ring;
        double y = r.top() + 20;
        const double x = r.left() + 13;
        const double w = r.width() - 26;
        kit.box(r, 12, QColor(0x22, 0x25, 0x2c));
        auto head = [&](const QString& words, const QColor& color){
            kit.text(words, x, y, 15, 600, color, Qt::AlignLeft, w);
            y += 14;
        };
        const Twitch::Phase phase = m_overlay_on ? m_overlay.phase : Twitch::Phase::AUTO_PLAY;
        if (m_raid_until > now_ms()){
            ring = NEW_AI;
            head(T("Welcome!"), NEW_AI);
            kit.para(m_raid, x, y, w, 18, Qt::white, 23, 5, 600);
            kit.box(r, 12, QColor(), ring, 2.6);
            return r.bottom();
        }
        if (m_overlay_on && phase == Twitch::Phase::VOTING && !m_overlay.choices.empty()){
            head(T("Vote for an idea"), Qt::white);
            size_t most = 1;
            for (const Twitch::Choice& choice : m_overlay.choices){
                most = std::max(most, (size_t)choice.votes);
            }
            y += 8;
            for (size_t c = 0; c < m_overlay.choices.size() && c < 3; c++){
                const Twitch::Choice& choice = m_overlay.choices[c];
                kit.text(QString("!%1 %2").arg(c + 1).arg(QString::fromStdString(choice.idea)), x, y + 4, 15, 500, Qt::white, Qt::AlignLeft, w - 36);
                kit.head(QString::number((qulonglong)choice.votes), r.right() - 13, y + 4, 20, Qt::white, 0, Qt::AlignRight);
                const QRectF track(x, y + 16, w, 6);
                kit.box(track, 3, QColor(0x37, 0x3c, 0x46));
                kit.box(QRectF(x, y + 16, std::max(0.0, w * (double)choice.votes / (double)most), 6), 3, Qt::white);
                y += 35;
            }
        }else if (m_overlay_on && phase == Twitch::Phase::DEVIATION){
            ring = NEW_AI;
            head(T("The AI is playing"), NEW_AI);
            y = kit.para(QString::fromStdString(m_overlay.deviation), x, y, w, 20, Qt::white, 24, 2, 600);
            if (!m_overlay.deviation_by.empty()){
                kit.text(T("Idea by %1").arg(QString::fromStdString(m_overlay.deviation_by)), x, y + 10, 15, 500, soft, Qt::AlignLeft, w);
            }
            kit.text(T("%1 left, then the story").arg(clock_words(m_overlay.remaining_ms)), x, r.bottom() - 20, 15, 500, soft, Qt::AlignLeft, w);
        }else if (predicting()){
            ring = NEW_BLUE;
            const bool open = m_predict_until > now_ms();
            head(open ? T("Predict it, %1 left").arg(clock_words(m_predict_until - now_ms())) : T("The outcome"), QColor(0x7d, 0xb5, 0xff));
            y = kit.para(m_predict, x, y, w, 15, Qt::white, 19, open ? 2 : 6, 600) + 4;
            if (open){
                const double most = (double)std::max<size_t>(1, m_wins + m_losses);
                const std::pair<const char*, size_t> rows[] = {{"!bet win", m_wins}, {"!bet lose", m_losses}};
                for (const auto& [words, count] : rows){
                    kit.text(words, x, y + 8, 15, 500, Qt::white);
                    kit.head(QString::number((qulonglong)count), r.right() - 13, y + 8, 20, Qt::white, 0, Qt::AlignRight);
                    kit.box(QRectF(x, y + 20, w, 6), 3, QColor(0x37, 0x3c, 0x46));
                    kit.box(QRectF(x, y + 20, w * (double)count / most, 6), 3, words[5] == 'w' ? NEW_OK : NEW_BAD);
                    y += 34;
                }
            }
        }else if (m_overlay_on && !m_overlay.last_idea.empty()){
            ring = NEW_OK;
            head(QString::fromStdString(m_overlay.last_outcome), NEW_OK);
            y = kit.para(QString::fromStdString(m_overlay.last_idea), x, y, w, 20, Qt::white, 24, 2, 600);
            if (!m_overlay.last_by.empty()){
                kit.text(T("Idea by %1").arg(QString::fromStdString(m_overlay.last_by)), x, y + 10, 15, 500, soft, Qt::AlignLeft, w);
            }
        }else if (!m_story.part.empty()){
            head(T("Story"), soft);
            y = kit.para(T(m_story.part.c_str()), x, y, w, 19, Qt::white, 23, 2, 600);
            const size_t had = badges_had_count(m_story);
            if (!m_story.badges.empty()){
                kit.text(T("Badge %1 of %2").arg((qulonglong)had).arg((qulonglong)m_story.badges.size()), x, r.bottom() - 34, 15, 500, soft);
            }
            const double part = m_story.part_count > 0 ? clamp01((double)(m_story.part_number > 0 ? m_story.part_number - 1 : 0) / (double)m_story.part_count) : 0;
            kit.box(QRectF(x, r.bottom() - 20, w, 6), 3, QColor(0x37, 0x3c, 0x46));
            kit.box(QRectF(x, r.bottom() - 20, w * part, 6), 3, NEW_BLUE);
        }else{
            head(T("Nothing to vote on yet"), Qt::white);
            kit.para(T("As soon as a story runs, a viewer can type !detour with an idea."), x, y + 2, w, 15, soft, 20, 4);
        }
        if (ring.isValid()){
            kit.box(r, 12, QColor(), ring, 2.6);
        }
        return r.bottom();
    }
    static QString clock_words(int64_t ms){
        const int64_t seconds = std::max<int64_t>(0, ms / 1000);
        return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
    }

    //  What a viewer wrote is drawn as text, the newest at the bottom.
    void paint_chat(Kit& kit, const QRectF& r){
        const QColor soft(0xa2, 0xa8, 0xb3);
        if (m_lines.empty()){
            const QString why = m_channel.isEmpty() ? T("Fill in your channel in the settings of the stream, then the chat comes here.")
                : m_reader.connected() ? T("The chat is quiet.") : T("Connecting to the chat...");
            kit.para(why, r.left(), r.top(), r.width(), 15, soft, 20, 6);
            return;
        }
        kit.p.save();
        kit.p.setClipRect(r, Qt::IntersectClip);
        const QFont font = ui_font(15.5, 500);
        const QFont bold = ui_font(15.5, 600);
        double y = r.bottom();
        for (size_t c = m_lines.size(); c-- > 0 && y > r.top();){
            const DirectStream::ChatLine& line = m_lines[c];
            const QString name = line.name.isEmpty() ? QString::fromStdString(line.login) : line.name;
            const double name_w = text_width(bold, name) + 7;
            //  (The name takes the room of the first words.)
            const double space = std::max(1.0, text_width(font, " "));
            const QString pad((int)std::ceil(name_w / space), QChar(0x00a0));
            QStringList lines = wrap_text(font, pad + line.text.simplified(), r.width());
            if (lines.size() > 4){
                lines = lines.mid(0, 4);
                lines.back() += QChar(0x2026);
            }
            y -= lines.size() * 20 + 5;
            kit.text(name, r.left(), y + 11, 15.5, 600, line.color.isValid() ? line.color : NEW_BLUE);
            for (int k = 0; k < (int)lines.size(); k++){
                kit.text(k == 0 ? lines[k].mid(pad.size()) : lines[k], r.left() + (k == 0 ? name_w : 0), y + 11 + k * 20, 15.5, 500, Qt::white);
            }
        }
        kit.p.restore();
    }

    //  ---- below it: how it goes

    void paint_moments(Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(36, 588, 836, 276);
        kit.box(r, 18, s.panel);
        kit.text(T("Moments of this stream"), r.left() + 24, r.top() + 30, 20, 600, s.tx);
        //  The last ones, and what may be the next.
        const std::vector<StreamMoment>& all = StreamMoments::instance().all();
        const size_t shown = std::min<size_t>(2, all.size());
        for (size_t c = 0; c < shown; c++){
            paint_moment(kit, QRectF(r.left() + 24 + 202 * (double)c, r.top() + 56, 188, 200), all[all.size() - shown + c]);
        }
        const QRectF last(r.left() + 24 + 202 * (double)shown, r.top() + 56, 188.0 + (shown == 0 ? 404 : 0), 200);
        kit.box(last, 14, Qt::transparent, s.line, 2);
        kit.icon("star", last.center().x(), last.top() + 62, 38, s.dim, 2);
        QString badge;
        for (size_t c = 0; m_story.running && c < m_story.badges.size() && badge.isEmpty(); c++){
            if (c >= m_story.badges_had.size() || !m_story.badges_had[c]){
                badge = QString::fromStdString(m_story.badges[c]);
            }
        }
        if (shown == 0){
            kit.para(T("Badges, shinies, legendaries and ideas that work come here, with a clip on Twitch of each."), last.left() + 24, last.top() + 112, last.width() - 48, 17, s.mut, 24, 3);
        }else{
            const double y = kit.para(badge.isEmpty() ? T("The next moment") : T("Next: %1").arg(badge), last.left() + 13, last.top() + 134, last.width() - 22, 16, s.tx, 20, 1, 600);
            kit.para((bool)Twitch::global_twitch_settings().CLIPS ? T("It becomes a clip by itself") : T("With a marker in the video"), last.left() + 13, y + 3, last.width() - 22, 14, s.mut, 18, 2);
        }
        //  The numbers.
        const size_t clips = StreamMoments::instance().count(false);
        const size_t ideas = StreamMoments::instance().count(true);
        const std::vector<std::pair<QString, QString>> numbers{
            {QString::number(clips), clips == 1 ? T("clip") : T("clips")},
            {QString::number(ideas), ideas == 1 ? T("idea of the chat") : T("ideas of the chat")},
            {QString::number(m_lines.size()), T("lines of chat")},
        };
        double ny = r.top() + 66;
        for (const auto& [number, words] : numbers){
            const double w = kit.head(number, 678, ny, 44, s.tx);
            kit.text(words, 678 + w + 12, ny + 6, 16, 500, s.mut, Qt::AlignLeft, r.right() - 690 - w - 12);
            ny += 54;
        }
        if (is_live(m_live) && m_live.error.isEmpty()){
            kit.text(T("%1 fps, %2 Mbit").arg(QString::number(m_live.fps, 'f', 0), QString::number(m_live.kbps / 1000, 'f', 1)), 678, r.bottom() - 32, 14, 500, s.dim, Qt::AlignLeft, r.right() - 690);
        }
        if (!m_live.error.isEmpty()){
            kit.text(m_live.error, 678, r.bottom() - 32, 14, 500, NEW_BAD, Qt::AlignLeft, r.right() - 690);
        }
    }

    void paint_moment(Kit& kit, const QRectF& r, const StreamMoment& moment){
        const Skin& s = kit.s;
        const QString id = "clip:" + moment.clip;
        const bool over = !moment.clip.isEmpty() && kit.hit(id, r);
        kit.box(r, 14, s.ctl);
        kit.p.save();
        QPainterPath round;
        round.addRoundedRect(r, 14, 14);
        kit.p.setClipPath(round, Qt::IntersectClip);
        const QRectF top(r.left(), r.top(), r.width(), 125);
        if (moment.picture.isNull()){
            kit.p.fillRect(top, s.bg);
            kit.icon("star", top.center().x(), top.center().y(), 40, NEW_WARN, 2, true);
        }else{
            kit.live_picture(moment.picture, top, 0);
        }
        kit.p.restore();
        if (!moment.clip.isEmpty()){
            const QPointF middle = top.center();
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(over ? NEW_BLUE : QColor(0, 0, 0, 150));
            kit.p.drawEllipse(middle, 21, 21);
            kit.icon("play", middle.x() + 1, middle.y(), 20, Qt::white, 2, true);
        }
        const double y = kit.para(moment.what, r.left() + 13, r.top() + 134, r.width() - 22, 16, s.tx, 20, 1, 600);
        const QString time = QDateTime::fromMSecsSinceEpoch(moment.when).toString("HH:mm");
        const QString length = QString("%1:%2").arg(moment.seconds / 60).arg(moment.seconds % 60, 2, 10, QChar('0'));
        kit.para(
            time + ", " + (!moment.clip.isEmpty() ? T("a clip of %1").arg(length) : moment.idea ? T("an idea of the chat") : T("a marker in the video")),
            r.left() + 13, y + 3, r.width() - 22, 14, s.mut, 18, 2
        );
        if (!moment.clip.isEmpty()){
            kit.focus(id, r, 14);
        }
    }

    //  ---- on the right: what the chat may do, who plays, who hears of it

    void paint_side_panel(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(892, 100, 404, 764);
        kit.box(r, 18, s.panel);
        kit.segment({{"side:chat", T("Chat")}, {"side:players", T("Players")}, {"side:news", T("News")}}, "side:" + m_side, r.left() + 20, r.top() + 12);
        if (m_side == "players"){
            paint_players(canvas, kit, r);
        }else if (m_side == "news"){
            paint_news(canvas, kit, r);
        }else{
            paint_may(kit, r);
        }
    }
    void row(Kit& kit, const QRectF& r, double& y, const QString& id, const QString& name, const QString& more, bool on){
        kit.text(name, r.left() + 22, y + 18, 18, 600, kit.s.tx, Qt::AlignLeft, 290);
        kit.text(more, r.left() + 22, y + 42, 15, 500, kit.s.mut, Qt::AlignLeft, 290);
        kit.toggle(id, r.right() - 72, y + 30, on);
        y += 66;
    }
    void paint_may(Kit& kit, const QRectF& r){
        const Skin& s = kit.s;
        const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        double y = r.top() + 70;
        row(kit, r, y, "chat-detours", T("Choose what happens"), T("!detour, then the chat votes"), m_test || (bool)settings.CHAT_DETOURS);
        row(kit, r, y, "chat-predict", T("Predict"), T("!bet win or !bet lose"), (bool)settings.COMMENTARY_PREDICTIONS);
        row(kit, r, y, "chat-blob", T("Talk to Blob"), T("!blob and a question"), (bool)settings.COMMENTARY && (bool)settings.COMMENTARY_ANSWER);
        row(kit, r, y, "chat-join", T("Play along"), T("!join, each in turn"), m_coop.chat);
        row(kit, r, y, "chat-clips", T("Make clips"), T("of badges, shinies and legendaries"), (bool)settings.CLIPS);
        const QRectF never(r.left() + 22, y + 14, r.width() - 44, 168);
        kit.box(never, 16, s.bg);
        kit.text(T("What the chat may never do"), never.left() + 18, never.top() + 26, 17, 600, s.tx, Qt::AlignLeft, never.width() - 36);
        kit.para(T("Sell, trade, release, save or press HOME. Such an idea gets a no at once, with the reason. A moderator refuses one with !no."),
            never.left() + 18, never.top() + 44, never.width() - 36, 16, s.mut, 22, 5);
        const QString more = T("All settings of the stream");
        kit.button("all-twitch", more, QRectF(r.left() + 22, r.bottom() - 70, r.width() - 44, 48), Press::PLAIN, "gear");
    }
    void paint_players(Canvas& canvas, Kit& kit, const QRectF& r){
        const Skin& s = kit.s;
        double y = r.top() + 70;
        for (int c = 0; c < 4; c++){
            const int seat = c - 1;
            const DirectStream::CoopPlayer* player = nullptr;
            for (const DirectStream::CoopPlayer& one : m_coop.players){
                if (one.player == c + 1){
                    player = &one;
                }
            }
            const bool here = c == 0 || (player != nullptr && player->connected);
            QString more = T("still free");
            if (c == 0){
                more = T("your own controller, or the program");
            }else if (player != nullptr){
                more = player->how == DirectStream::CoopPlayer::How::VIEWER ? T("%1, from the chat").arg(QString::fromStdString(player->name))
                    : player->how == DirectStream::CoopPlayer::How::GAMEPAD ? T("a gamepad on this PC") : T("a friend over the internet");
                if (player->connected && player->delay_ms >= 0){
                    more += QString(", %1 ms").arg(player->delay_ms);
                }else if (!player->connected){
                    more += ", " + T("invited");
                }
            }else if (!m_test && RemotePlay::seat_added(seat)){
                more = T("invited");
            }
            const QPointF center(r.left() + 41, y + 32);
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(here ? NEW_OK : s.ctl);
            kit.p.drawEllipse(center, 19, 19);
            kit.head(QString::number(c + 1), center.x(), center.y(), 25, here ? NEW_ON_BLUE : s.tx, 0, Qt::AlignHCenter);
            kit.text(c == 0 ? T("You") : T("Player %1").arg(c + 1), r.left() + 74, y + 21, 17, 600, s.tx, Qt::AlignLeft, 290);
            kit.text(more, r.left() + 74, y + 43, 15, 500, s.mut, Qt::AlignLeft, 296);
            y += 72;
            kit.line(r.left() + 22, y - 4, r.right() - 22, y - 4, s.line);
        }
        std::string code;
        for (int seat = 0; seat < RemotePlay::SEATS && code.empty() && !m_test; seat++){
            code = RemotePlay::seat_code(seat);
        }
        if (m_test){
            code = "K7P4X-R2M9T";
        }
        const std::string link = m_test ? std::string("https://example.test/") : RemotePlay::invitation_link();
        const QRectF box(r.left() + 22, y + 12, r.width() - 44, 200);
        kit.box(box, 16, s.bg);
        if (code.empty()){
            kit.text(T("Play with a friend"), box.left() + 20, box.top() + 28, 17, 600, s.tx);
            kit.para(T("A friend needs only a browser, with a keyboard or a controller. You give them a link and a code."), box.left() + 20, box.top() + 48, box.width() - 40, 16, s.mut, 23, 5);
        }else{
            kit.text(T("The invitation"), box.left() + 20, box.top() + 28, 17, 600, s.tx);
            kit.head(QString::fromStdString(code), box.left() + 20, box.top() + 74, 50, s.tx, box.width() - 40);
            kit.para(T("Works in the browser, with a keyboard or a controller. Unused, it is valid for half an hour."), box.left() + 20, box.top() + 110, box.width() - 40, 15, s.mut, 21, 4);
        }
        const double by = r.bottom() - 124;
        if (link.empty()){
            kit.button("invite", T("Invite someone"), QRectF(box.left(), by, box.width(), 50), Press::BLUE, "plus", (bool)canvas.app().player2 || m_test);
        }else{
            kit.button("copy-link", m_copied > 0 ? T("Copied") : T("Copy the link"), QRectF(box.left(), by, box.width() - 62, 50), Press::BLUE, m_copied > 0 ? "ok" : "copy");
            kit.button("invite", QString(), QRectF(box.right() - 52, by, 52, 50), Press::PLAIN, "gear");
        }
        kit.para(T("Players see the game with its sound. They cannot press HOME."), box.left(), by + 62, box.width(), 15, s.mut, 21, 2);
    }
    void paint_news(Canvas& canvas, Kit& kit, const QRectF& r){
        const Skin& s = kit.s;
        double y = r.top() + 70;
        row(kit, r, y, "news-discord", QString("Discord"), T("what plays, as your status"), canvas.app().discord_on && canvas.app().discord_on() > 0);
        const QRectF box(r.left() + 22, y + 14, r.width() - 44, 190);
        kit.box(box, 16, s.bg);
        kit.text(T("On your phone"), box.left() + 18, box.top() + 26, 17, 600, s.tx);
        kit.para(T("The same news, without Discord: in the settings of the news. The log and Stop in your phone's browser: turn on \"Watch in the browser\" in the settings."),
            box.left() + 18, box.top() + 44, box.width() - 36, 16, s.mut, 22, 6);
        kit.button("all-discord", T("All settings of the news"), QRectF(r.left() + 22, r.bottom() - 70, r.width() - 44, 48), Press::PLAIN, "gear");
    }

    const bool m_test;
    QString m_channel;
    QString m_side = "chat";
    double m_wait = 0;
    double m_copied = 0;
    DirectStream::Status m_live;
    DirectStream::ChatReader m_reader;
    uint64_t m_serial = 0;
    std::vector<DirectStream::ChatLine> m_lines;
    bool m_overlay_on = false;
    Twitch::StreamStatus m_overlay;
    StoryProgress m_story;
    DirectStream::CoopStatus m_coop;
    bool m_said = false;
    static constexpr int64_t PREDICT_MS = 120000;
    uint64_t m_line_seen = 0;
    QString m_predict;                  //  what the chat may predict, or how it went
    int64_t m_predict_until = 0;
    int64_t m_result_until = 0;
    std::string m_predict_after;        //  the last line of the chat before it
    size_t m_wins = 0;
    size_t m_losses = 0;
    QString m_raid;
    int64_t m_raid_until = 0;
    Commentary::Line m_line;
    QImage m_blob;
    Avatar::Pose m_pose;
    Avatar::Style m_style = Avatar::Style::BLOB;
};



//  Link trade: two Switches with FireRed / LeafGreen next to each other. The
//  trading is the program "Trade Between Two Switches"; this is its screen.
//  Which Pokemon, whether they come back, and what happens at this moment.
//  Its list shows, for every game with a trade, what one of the two saves of the
//  player can only get from the other.
class TradeRoom : public GameRoom{
public:
    TradeRoom(Canvas& canvas, int game)
        : GameRoom(canvas, game, TRADE_PROGRAM)
        , m_test(canvas.test_mode())
    {
        m_look = false;
        read_choices();
        read_lists();
    }

    virtual const char* arm() const override{
        return "together";
    }
    virtual bool is_trade_room() const override{
        return true;
    }

    //  The list of what only comes by trading, at the game with this key
    //  ("PokemonSV"). One that is not on it: the page as it was.
    void show_list(const QString& game){
        for (size_t c = 0; c < m_lists.size(); c++){
            if (m_lists[c].game->id == game.toStdString()){
                m_list = c;
                m_list_open = true;
                m_list_scroll = 0;
            }
        }
    }

    virtual QString first_focus() const override{
        return "start";
    }
    virtual double calm_interval() const override{
        return 0.4;
    }
    virtual bool can_paint_part() const override{
        return false;
    }

    virtual void step(double dt) override{
        GameRoom::step(dt);
        m_pulse += dt;
        m_other_wait += dt;
        if (m_other_wait >= 0.25){
            m_other_wait = 0;
            if (m_canvas->app().second_picture && running_here()){
                double fps = 0;
                QSize full;
                const QImage image = m_canvas->app().second_picture(fps, 640, full);
                if (!image.isNull()){
                    m_other = image;
                }
            }
        }
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "to-stream"){
            canvas.go_room("together");
        }else if (id == "to-trade"){
            //  (Here already.)
        }else if (id.startsWith("mode:")){
            if (!running_here()){
                m_mode = id.mid(5);
                write_choices();
            }
        }else if (id == "list:open"){
            read_lists();
            m_list_open = true;
            m_list_scroll = 0;
        }else if (id == "list:close"){
            m_list_open = false;
        }else if (id == "list:go"){
            m_list_open = false;
            if (const HomeProgram* program = list_program(); program != nullptr && program->name != TRADE_PROGRAM && !running_here()){
                write_choices();
                canvas.open_program_page(program->game, program->name, false);
            }
        }else if (id.startsWith("list:")){
            m_list = (size_t)std::max(0, id.mid(5).toInt());
            m_list_scroll = 0;
        }else if (id.startsWith("slot:")){
            if (!running_here() && taps()){
                const int slot = id.mid(5, 1).toInt();
                if (slot >= 0 && slot < 6){
                    m_ticked[slot] = !m_ticked[slot];
                    write_choices();
                }
            }
        }else if (id == "trade-gear"){
            if (!running_here()){
                write_choices();
                canvas.open_program_page(m_game, TRADE_PROGRAM, false);
            }
        }else if (id == "start"){
            if (!running_here()){
                forget_run();
                write_choices();
            }
            start(canvas);
        }else if (id == "room-back"){
            canvas.go_room("together");
        }else{
            GameRoom::activate(canvas, id);
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (!m_error_card.isEmpty()){
            activate(canvas, "errcard:close");
        }else if (m_list_open){
            activate(canvas, "list:close");
        }else{
            canvas.go_room("together");
        }
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        (void)at;
        if (!m_list_open || !m_error_card.isEmpty()){
            return false;
        }
        m_list_scroll = std::clamp(m_list_scroll - delta * 0.9, 0.0, m_list_most);
        return true;
    }
    virtual QString state() const override{
        return "mode=" + m_mode + (m_list_open ? ";list=" + QString::number(m_list) : QString()) + ";stage=" + QString::number(m_stage) + ";trades=" + QString::number(m_trades) + ";evolved=" + QString::number(m_evolved.size());
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        relayout();
        Kit kit(canvas, painter);
        const double head_end = together_head(kit, true);
        if (m_list_open && m_error_card.isEmpty()){
            paint_list(kit);
            return;
        }
        if (!running_here()){
            kit.para(T("Put both players before the lady of the DIRECT CORNER, upstairs in a Pokémon Center, with two or more Pokémon each."),
                head_end + 28, 30, 1290 - head_end - 28, 15.5, kit.s.mut, 21, 2);
        }
        paint_side_of(canvas, kit, 0, LEFT);
        paint_side_of(canvas, kit, 1, RIGHT);
        paint_link(kit);
        paint_wishes(kit);
        paint_start(canvas, kit);
        if (!m_error_card.isEmpty()){
            paint_wrong(kit);
        }
        if (m_toast_left > 0){
            paint_note(kit, m_toast, std::min(1.0, m_toast_left / 0.3));
        }
    }

protected:
    const QRectF LEFT{36, 100, 540, 360};
    const QRectF RIGHT{756, 100, 540, 360};

    virtual void relayout() override{
        GameRoom::relayout();
        m_video_rect = Kit::on_canvas(LEFT);
        set_width();
    }

    //  ---- what can only come by trading

    //  The player taps which ones go.
    bool taps() const{
        return m_mode == "back-and-forth" || m_mode == "for-good";
    }
    void read_lists(){
        m_lists.clear();
        const std::vector<Collection::Save> saves = m_test ? sample_saves() : Collection::saves();
        for (const Pokemon::TradeGuide::Game& game : Pokemon::TradeGuide::games()){
            m_lists.emplace_back(TradeCollection::game_list(saves, game));
        }
    }
    //  For the pictures of the tests.
    static std::vector<Collection::Save> sample_saves(){
        std::vector<Collection::Save> saves(2);
        saves[0].id = {"1", "PokemonFRLG", "firered"};
        for (const char* slug : {"ekans", "oddish", "mankey", "growlithe", "haunter", "kadabra", "scyther", "elekid"}){
            saves[0].species[slug].boxes = 1;
        }
        saves[1].id = {"2", "PokemonFRLG", "leafgreen"};
        for (const char* slug : {"sandshrew", "vulpix", "bellsprout", "machoke", "pinsir", "magby"}){
            saves[1].species[slug].boxes = 1;
        }
        return saves;
    }
    static QString species_name(const std::string& slug){
        const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slug);
        if (names != nullptr){
            return QString::fromStdString(names->display_name());
        }
        QString name = QString::fromStdString(slug);
        if (!name.isEmpty()){
            name[0] = name[0].toUpper();
        }
        return name;
    }
    static QString game_name(const Pokemon::TradeGuide::Game& game){
        const QString name = QString::fromStdString(game.versions[0].name);
        return game.two_versions() ? name + " / " + QString::fromStdString(game.versions[1].name) : name;
    }
    //  "LeafGreen", or "Switch 2" in a game without versions.
    static QString side_name(const TradeCollection::GameList& list, int side){
        const int version = Pokemon::TradeGuide::version_index(*list.game, list.saves[(size_t)side].version);
        if (!list.game->two_versions() || version < 0 || list.saves[0].version == list.saves[1].version){
            return side == 0 ? T("Switch 1") : T("Switch 2");
        }
        return QString::fromStdString(list.game->versions[(size_t)version].name);
    }
    //  The program that trades in the game of the list. nullptr: there is none.
    const HomeProgram* list_program() const{
        if (m_list >= m_lists.size() || !m_lists[m_list].game->has_program){
            return nullptr;
        }
        const std::string& game = m_lists[m_list].game->id;
        for (const HomeProgram& program : m_canvas->request().programs){
            if (game == "PokemonFRLG" ? program.name == TRADE_PROGRAM : program.id.toStdString() == game + ":TradeHelper"){
                return &program;
            }
        }
        return nullptr;
    }
    static QString how(const TradeCollection::GameList& list, const Pokemon::TradeGuide::Wish& wish){
        if (!wish.ready()){
            return wish.first.empty() ? T("Neither game has it yet") : T("First get %1 in %2").arg(species_name(wish.first), side_name(list, wish.first_side));
        }
        const QString from = side_name(list, wish.from);
        if (wish.give == wish.slug){
            return T("Trade the one of %1, and back").arg(from);
        }
        if (!wish.partner.empty()){
            return T("%1 of %2 evolves when it is traded for %3").arg(species_name(wish.give), from, species_name(wish.partner));
        }
        if (!wish.item.empty()){
            return T("%1 of %2 evolves in a trade when it holds a %3").arg(species_name(wish.give), from, QString::fromStdString(wish.item));
        }
        return T("%1 of %2 evolves in a trade").arg(species_name(wish.give), from);
    }

    void paint_list(Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(36, 100, 1260, 768);
        kit.box(r, 18, s.panel);
        const double x = r.left() + 26;
        kit.text(T("What you can still get by trading"), x, r.top() + 34, 22, 600, s.tx, Qt::AlignLeft, r.width() - 130);
        kit.button("list:close", QString(), QRectF(r.right() - 22 - 46, r.top() + 12, 46, 46), Press::PLAIN, "close");
        if (m_lists.empty()){
            return;
        }
        m_list = std::min(m_list, m_lists.size() - 1);
        const TradeCollection::GameList& list = m_lists[m_list];
        double tab = x;
        for (size_t c = 0; c < m_lists.size(); c++){
            const QString name = game_name(*m_lists[c].game);
            const double w = text_width(ui_font(16, 600), name) + 28;
            const QRectF place(tab, r.top() + 68, w, 40);
            const QString id = "list:" + QString::number(c);
            const bool over = kit.hit(id, place);
            if (c == m_list || over){
                kit.box(place, 11, c == m_list ? s.ctl : with_alpha(s.ctl, 0.45));
            }
            kit.text(name, place.center().x(), place.center().y(), 16, 600, c == m_list ? s.tx : s.mut, Qt::AlignHCenter);
            kit.focus(id, place, 11);
            tab += w + 6;
        }
        QString about;
        if (!list.known()){
            about = T("The collection knows nothing of these games yet, so this is everything that needs a trade.");
        }else if (list.installations[0].empty() || list.installations[1].empty()){
            about = T("The collection knows only %1. For the other one, this is everything that needs a trade.").arg(side_name(list, list.installations[0].empty() ? 1 : 0));
        }else{
            about = T("From your collection. Everything can go there and back: then both games have it, and nobody loses anything.");
        }
        kit.text(about, x, r.top() + 132, 16, 500, s.mut, Qt::AlignLeft, r.width() - 52);

        //  One column for each of the two.
        const QRectF area(r.left() + 12, r.top() + 188, r.width() - 24, r.height() - 188 - 84);
        const double width = (r.width() - 52 - 24) / 2;
        constexpr double STEP = 54;
        int most = 0;
        for (int side = 0; side < 2; side++){
            int count = 0;
            int now = 0;
            for (const Pokemon::TradeGuide::Wish& wish : list.wishes){
                count += wish.side == side;
                now += wish.side == side && wish.ready();
            }
            most = std::max(most, count);
            const double left = x + side * (width + 24);
            const double w = kit.text(side_name(list, side), left, r.top() + 166, 19, 600, s.tx);
            kit.text(count == 0 ? T("has everything") : T("%1 to go, %2 can be traded now").arg(count).arg(now), left + w + 12, r.top() + 167, 15.5, 500, s.mut, Qt::AlignLeft, width - w - 20);
        }
        m_list_most = std::max(0.0, most * STEP - area.height());
        m_list_scroll = std::clamp(m_list_scroll, 0.0, m_list_most);
        kit.p.save();
        kit.p.setClipRect(area, Qt::IntersectClip);
        double y[2] = {area.top() - m_list_scroll, area.top() - m_list_scroll};
        for (const Pokemon::TradeGuide::Wish& wish : list.wishes){
            double& top = y[wish.side];
            if (top + STEP > area.top() && top < area.bottom()){
                const double left = x + wish.side * (width + 24);
                paint_ball(kit, QPointF(left + 15, top + STEP / 2), 11, wish.ready(), s);
                kit.text(species_name(wish.slug), left + 40, top + STEP / 2 - 10, 17, 600, wish.ready() ? s.tx : s.mut, Qt::AlignLeft, width - 60);
                kit.text(how(list, wish), left + 40, top + STEP / 2 + 12, 14.5, 500, s.mut, Qt::AlignLeft, width - 60);
            }
            top += STEP;
        }
        kit.p.restore();
        if (m_list_most > 1){
            const double part = area.height() / (area.height() + m_list_most);
            kit.box(QRectF(r.right() - 14, area.top() + area.height() * (1 - part) * m_list_scroll / m_list_most, 5, area.height() * part), 2.5, s.dim);
        }

        //  Who does the trading.
        const double by = r.bottom() - 68;
        const auto beside = [&](const QString& words, double left){
            const double room = r.right() - 26 - left;
            const double lines = wrap_text(ui_font(16, 500), words, room).size() > 1 ? 2 : 1;
            kit.para(words, left, by + 25 - 11 * lines, room, 16, s.mut, 22, 2);
        };
        if (list.game->id == "PokemonFRLG"){
            const double w = kit.button_at("list:close", T("To the trading"), x, by, 50, Press::BLUE, "swap");
            beside(T("Put them in the parties of the two games. AIPlaysAll trades what this list says, there and back."), x + w + 20);
        }else if (const HomeProgram* program = list_program(); program != nullptr){
            const double w = kit.button_at("list:go", T("Open the Trade Helper"), x, by, 50, Press::BLUE, "swap", !running_here());
            beside(T("Put them in the boxes of the two games. This program finds them there and trades them, there and back (experimental)."), x + w + 20);
        }else{
            beside(T("AIPlaysAll cannot trade in this game by itself yet: trade these by hand, with this list next to you."), x);
        }
    }

    //  ---- the choices: the settings of the program itself

    static const char* settings_key(){
        return "PokemonFRLG:TradeBetweenSwitches";
    }
    void read_choices(){
        if (m_test){
            return;
        }
        const JsonValue* saved = PERSISTENT_SETTINGS().panels.get_value(settings_key());
        const JsonObject* options = saved == nullptr ? nullptr : saved->to_object();
        if (options == nullptr){
            return;
        }
        if (const std::string* mode = options->get_string("MODE"); mode != nullptr){
            m_mode = QString::fromStdString(*mode);
        }
        if (const JsonObject* slots_of = options->get_object("SLOTS"); slots_of != nullptr){
            for (int c = 0; c < 6; c++){
                bool on = false;
                slots_of->read_boolean(on, "SLOT_" + std::to_string(c + 1));
                m_ticked[c] = on;
            }
        }
        const JsonObject* setup = options->get_object("ConsoleSetup");
        const JsonArray* devices = setup == nullptr ? nullptr : setup->get_array("DeviceList");
        for (size_t c = 0; devices != nullptr && c < devices->size() && c < 2; c++){
            const JsonObject* device = (*devices)[c].to_object();
            if (device == nullptr){
                continue;
            }
            if (const JsonObject* controller = device->get_object("Controller"); controller != nullptr){
                const std::string* chosen = controller->get_string("Interface");
                m_board_chosen[c] = chosen != nullptr && *chosen != "None" && !chosen->empty();
            }
            if (const JsonObject* video = device->get_object("Video"); video != nullptr){
                const std::string* chosen = video->get_string("SourceType");
                m_picture_chosen[c] = chosen != nullptr && *chosen != "None" && *chosen != "NoneChosen" && !chosen->empty();
            }
        }
    }
    void write_choices(){
        if (m_test){
            return;
        }
        //  What was changed in its options is kept first; they are read again later.
        release_options();
        JsonObject& panels = PERSISTENT_SETTINGS().panels;
        JsonValue& saved = panels[settings_key()];
        if (saved.to_object() == nullptr){
            saved = JsonObject();
        }
        JsonObject& options = *saved.to_object();
        options["MODE"] = m_mode.toStdString();
        JsonValue& ticks = options["SLOTS"];
        if (ticks.to_object() == nullptr){
            ticks = JsonObject();
        }
        for (int c = 0; c < 6; c++){
            (*ticks.to_object())["SLOT_" + std::to_string(c + 1)] = m_ticked[c];
        }
    }

    //  ---- what the program says while it trades

    enum Stage{ WAITING, LOOKING, LINKED, THERE, BACK, DONE };
    void forget_run(){
        m_stage = LOOKING;
        m_trades = 0;
        m_evolved.clear();
        m_now[0] = m_now[1] = -1;
        for (auto& side : m_names){
            for (QString& name : side){
                name.clear();
            }
        }
        m_result.clear();
    }
    virtual void look_what_happens() override{
        GameRoom::look_what_happens();
        std::vector<const LogEntry*> fresh;
        for (size_t c = m_log.size(); c-- > 0 && m_log[c].serial > m_trade_serial;){
            fresh.push_back(&m_log[c]);
        }
        for (size_t c = fresh.size(); c-- > 0;){
            m_trade_serial = fresh[c]->serial;
            if (fresh[c]->msec >= m_run_started_msec && (running_here() || m_stage != WAITING)){
                read_line(fresh[c]->text);
            }
        }
        const bool runs = running_here();
        if (runs && !m_ran){
            forget_run();
        }
        if (!runs && m_ran){
            read_lists();
            if (m_stage != DONE){
                m_stage = WAITING;
            }
        }
        m_ran = runs;
    }
    void read_line(const QString& text){
        static const QRegularExpression CONSOLE("Console (\\d)");
        static const QRegularExpression NAMED("slot (\\d): ([a-z][a-z0-9-]*)\\s*$");
        static const QRegularExpression PAIR("Pair (\\d+) of (\\d+): trading (back )?Console 0, slot (\\d), and Console 1, slot (\\d)");
        static const QRegularExpression EVOLVED("Console (\\d), slot (\\d), evolved");
        if (const QRegularExpressionMatch match = PAIR.match(text); match.hasMatch()){
            m_pair = match.captured(1).toInt();
            m_pairs = match.captured(2).toInt();
            if (m_stage == THERE || m_stage == BACK){
                m_trades++;
            }
            m_stage = match.captured(3).isEmpty() ? THERE : BACK;
            m_now[0] = match.captured(4).toInt() - 1;
            m_now[1] = match.captured(5).toInt() - 1;
            m_throw = m_pulse;
            return;
        }
        if (const QRegularExpressionMatch match = EVOLVED.match(text); match.hasMatch()){
            m_evolved.insert({match.captured(1).toInt(), match.captured(2).toInt() - 1});
            return;
        }
        if (const QRegularExpressionMatch match = NAMED.match(text); match.hasMatch()){
            const QRegularExpressionMatch console = CONSOLE.match(text);
            const int side = console.hasMatch() ? console.captured(1).toInt() : -1;
            const int slot = match.captured(1).toInt() - 1;
            if (side >= 0 && side < 2 && slot >= 0 && slot < 6){
                QString name = match.captured(2);
                name[0] = name[0].toUpper();
                m_names[side][slot] = name;
            }
            return;
        }
        if (text.contains("The two games are connected to each other")){
            m_stage = LINKED;
        }else if (text.contains("Everything is traded")){
            if (m_stage == THERE || m_stage == BACK){
                m_trades++;
            }
            m_stage = DONE;
            m_now[0] = m_now[1] = -1;
        }else if (text.contains("Neither party has a Pokemon that the other game misses")){
            m_result = T("Neither party has a Pokémon that the other game misses and can only get by trading. Put other ones in the parties: the list says which.");
            m_stage = DONE;
        }else if (text.contains("No Pokemon was found that evolves") || text.contains("Nothing was traded")){
            m_result = T("No Pokémon was found that evolves in a trade. One with a nickname is not recognized: tap it and choose \"There and back\".");
            m_stage = DONE;
        }
    }

    //  ---- one of the two

    void paint_side_of(Canvas& canvas, Kit& kit, int side, const QRectF& r){
        const Skin& s = kit.s;
        const bool runs = running_here();
        if (side == 0 && m_input.has_picture()){
            kit.box(r, 18, QColor(6, 6, 8));
            kit.live_picture(m_input.picture(), r, 18);
        }else if (side == 1 && runs && !m_other.isNull()){
            kit.box(r, 18, QColor(6, 6, 8));
            kit.live_picture(m_other, r, 18);
        }else{
            kit.box(r, 18, s.dark ? QColor(0x12, 0x14, 0x18) : QColor(0xe2, 0xe7, 0xee));
            machine(kit, "switch", r.center().x(), r.center().y() - 30, 170, s.mut);
            const QString why = side == 0 ? (m_board_chosen[0] && m_picture_chosen[0] ? T("Its picture comes as soon as the card gives one.") : T("Choose the board and the capture card of this Switch."))
                : m_test || (m_board_chosen[1] && m_picture_chosen[1]) ? T("Its picture comes when the trading starts.") : T("Choose the board and the capture card of the second Switch.");
            kit.para(why, r.left() + 60, r.center().y() + 74, r.width() - 120, 17, s.mut, 23, 3);
        }
        //  Its name, and its two cables.
        const double y = r.bottom() + 27;
        const double w = kit.text(side == 0 ? T("Switch 1") : T("Switch 2"), r.left() + 4, y, 21, 600, s.tx);
        kit.text(T("FireRed or LeafGreen"), r.left() + 14 + w, y + 1, 16, 500, s.mut);
        const bool board = m_test || (side == 0 ? m_board_ok || m_board_chosen[0] : m_board_chosen[1]);
        const bool picture = m_test || (side == 0 ? m_input.has_picture() || m_picture_chosen[0] : m_picture_chosen[1]);
        const double pw = 17 + text_width(ui_font(15, 500), T("Picture"));
        const double bw = 17 + text_width(ui_font(15, 500), T("Board"));
        kit.lamp(r.right() - 4 - pw, y, picture ? NEW_OK : s.dim, T("Picture"), 15);
        kit.lamp(r.right() - 22 - pw - bw, y, board ? NEW_OK : s.dim, T("Board"), 15);
        //  The party: six places. (Which Pokemon it is, is known once the program has read it.)
        for (int c = 0; c < 6; c++){
            const QRectF place(r.left() + c * 91, 514, 85, 72);
            const bool choose = taps() && !runs;
            const bool ticked = taps() && m_ticked[c];
            const bool now = m_now[side] == c;
            const bool evolved = m_evolved.count({side, c}) != 0;
            const QString id = "slot:" + QString::number(c) + (side == 0 ? "a" : "b");
            const bool over = choose && kit.hit(id, place, true, side == 0);
            const QColor ring = evolved ? NEW_OK : now || ticked ? NEW_BLUE : QColor();
            kit.box(place, 14, over ? s.ctl : s.panel, ring, 2.6);
            paint_ball(kit, QPointF(place.center().x(), place.top() + 27), 13, now || ticked || evolved, s);
            const QString name = m_names[side][c];
            kit.text(name.isEmpty() ? QString::number(c + 1) : name, place.center().x(), place.bottom() - 16, name.isEmpty() ? 15 : 12.5, 600,
                name.isEmpty() ? s.mut : s.tx, Qt::AlignHCenter, 80);
            kit.focus(id, place, 14);
        }
        (void)canvas;
    }
    static void paint_ball(Kit& kit, const QPointF& c, double r, bool on, const Skin& s){
        kit.p.save();
        kit.p.setRenderHint(QPainter::Antialiasing, true);
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(QColor(0xf2, 0xf2, 0xf2));
        kit.p.drawEllipse(c, r, r);
        kit.p.setBrush(on ? NEW_BLUE : s.dim);
        kit.p.drawPie(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), 0, 180 * 16);
        const QColor ink(0x14, 0x16, 0x1a);
        kit.p.setPen(QPen(ink, r * 0.17));
        kit.p.drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()));
        kit.p.setBrush(QColor(0xf2, 0xf2, 0xf2));
        kit.p.drawEllipse(c, r * 0.3, r * 0.3);
        if (!s.dark){
            //  (White on white has no edge.)
            kit.p.setBrush(Qt::NoBrush);
            kit.p.drawEllipse(c, r, r);
        }
        kit.p.restore();
    }

    //  ---- between them

    void paint_link(Kit& kit){
        const Skin& s = kit.s;
        const bool runs = running_here();
        const bool linked = m_stage >= LINKED;
        const double part = m_stage == WAITING ? 0 : m_stage == LOOKING ? 0.5 + 0.4 * std::sin(m_pulse * 1.6) : 1;
        const QRectF track(590, 278, 152, 6);
        kit.box(track, 3, s.ctl);
        if (part > 0){
            kit.box(QRectF(track.left(), track.top(), track.width() * part, 6), 3, linked ? NEW_OK : NEW_BLUE);
        }
        kit.icon("swap", 666, 226, 58, linked || !runs ? s.tx : s.dim, 2.4);
        QString words;
        QColor color = s.tx;
        switch (m_stage){
        case WAITING:   words = T("Not linked"); color = s.mut; break;
        case LOOKING:   words = T("Looking"); color = s.mut; break;
        case LINKED:    words = T("Linked"); color = NEW_OK; break;
        case THERE:     words = T("There"); break;
        case BACK:      words = T("And back"); break;
        case DONE:      words = T("Done"); color = NEW_OK; break;
        }
        kit.text(words, 666, 314, 18, 600, color, Qt::AlignHCenter);
        if (m_stage == THERE || m_stage == BACK){
            if (m_pairs > 1){
                kit.text(T("%1 of %2").arg(m_pair).arg(m_pairs), 666, 340, 15, 500, s.mut, Qt::AlignHCenter);
            }
            //  The two balls cross, once for each trade.
            const double p = eo(clamp01((m_pulse - m_throw) / 1.5));
            if (p < 1){
                const double high = std::sin(p * 3.14159265) * 92;
                paint_ball(kit, QPointF(306 + 720 * p, 250 - high), 27, true, s);
                paint_ball(kit, QPointF(1026 - 720 * p, 250 + high), 27, true, s);
            }
        }
    }

    //  ---- what the user wants

    void paint_wishes(Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(36, 606, 760, 262);
        kit.box(r, 18, s.panel);
        kit.text(T("What do you want?"), r.left() + 26, r.top() + 26, 20, 600, s.tx);
        const bool runs = running_here();
        const std::vector<std::array<QString, 3>> wishes{
            {QString("pokedex"), T("Fill both Pokédexes"), T("Finds what the other game can only get by trading. Everything comes back.")},
            {QString("evolve"), T("Let them evolve, then give them back"), T("Finds the ones that only evolve by trading.")},
            {QString("back-and-forth"), T("There and back"), T("Trades the Pokémon you tap, and back again.")},
            {QString("for-good"), T("For good"), T("What you tap stays on the other Switch.")},
        };
        double y = r.top() + 46;
        for (const auto& [mode, name, more] : wishes){
            const QRectF row(r.left() + 14, y, r.width() - 28, 50);
            const bool on = m_mode == mode;
            const QString id = "mode:" + mode;
            const bool over = !runs && kit.hit(id, row);
            if (on || over){
                kit.box(row, 14, on ? s.ctl : with_alpha(s.ctl, 0.45));
            }
            const QPointF dot(row.left() + 26, row.center().y());
            kit.p.setBrush(Qt::NoBrush);
            kit.p.setPen(QPen(on ? NEW_BLUE : s.dim, on ? 7 : 2));
            kit.p.drawEllipse(dot, on ? 8.5 : 11, on ? 8.5 : 11);
            kit.text(name, row.left() + 54, row.center().y() - 10, 17, 600, runs && !on ? s.dim : s.tx, Qt::AlignLeft, row.width() - 70);
            kit.text(more, row.left() + 54, row.center().y() + 12, 14.5, 500, s.mut, Qt::AlignLeft, row.width() - 70);
            kit.focus(id, row, 14);
            y += 53;
        }
    }

    //  What could be traded now in this game, and the way to the whole list.
    void paint_ready(Kit& kit, const QRectF& r){
        const Skin& s = kit.s;
        const double x = r.left() + 24;
        const double button = Kit::button_w(T("The list"), false, 16);
        kit.button("list:open", T("The list"), QRectF(r.right() - 20 - button, r.top() + 12, button, 38), Press::PLAIN, QString(), true, 16);
        const TradeCollection::GameList* list = nullptr;
        for (const TradeCollection::GameList& found : m_lists){
            if (found.game->id == "PokemonFRLG"){
                list = &found;
            }
        }
        std::vector<const Pokemon::TradeGuide::Wish*> now;
        if (list != nullptr){
            for (const Pokemon::TradeGuide::Wish& wish : list->wishes){
                if (wish.ready()){
                    now.emplace_back(&wish);
                }
            }
        }
        const double room = r.width() - 44 - button - 12;
        if (now.empty()){
            kit.text(T("Only by trading"), x, r.top() + 30, 20, 600, s.tx, Qt::AlignLeft, room);
            kit.para(list != nullptr && list->known()
                    ? T("Your collection has nothing now that the other game needs. The list says what to catch first.")
                    : T("What evolves in a trade, what only the other version has, and the other starters. The program reads both parties; the list has all of them."),
                x, r.top() + 60, r.width() - 48, 16, s.mut, 22, 5);
            return;
        }
        kit.text(now.size() == 1 ? T("1 to trade now") : T("%1 to trade now").arg(now.size()), x, r.top() + 30, 20, 600, s.tx, Qt::AlignLeft, room);
        double y = r.top() + 72;
        for (size_t c = 0; c < now.size() && c < 4; c++){
            const QString name = species_name(now[c]->slug);
            const double w = kit.text(name, x, y, 16.5, 600, s.tx);
            kit.text(T("for %1").arg(side_name(*list, now[c]->side)), x + w + 10, y, 15, 500, s.mut, Qt::AlignLeft, r.width() - 58 - w);
            y += 28;
        }
    }

    void paint_start(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        const QRectF r(814, 606, 482, 262);
        kit.box(r, 18, s.panel);
        const double x = r.left() + 24;
        const bool runs = running_here();
        const QString blocked = !runs && canvas.app_busy() ? T("Another program is playing in this installation. Stop it first.") : QString();
        if (!m_result.isEmpty()){
            kit.text(T("Nothing was traded"), x, r.top() + 30, 20, 600, NEW_WARN);
            kit.para(m_result, x, r.top() + 48, r.width() - 48, 16, s.tx, 22, 6);
        }else if (m_mode == "pokedex"){
            paint_ready(kit, r);
        }else if (m_mode == "evolve"){
            kit.text(T("Only evolves by trading"), x, r.top() + 30, 20, 600, s.tx);
            static const std::vector<std::pair<QString, QString>> PAIRS{
                {"Haunter", "Gengar"}, {"Machoke", "Machamp"}, {"Kadabra", "Alakazam"}, {"Graveler", "Golem"},
            };
            double y = r.top() + 68;
            for (const auto& [from, to] : PAIRS){
                kit.text(from, x, y, 16.5, 600, s.tx);
                kit.icon("forward", x + 112, y, 14, s.mut, 2.4);
                kit.text(to, x + 134, y, 16.5, 600, s.tx);
                //  In one of the two parties?
                bool here = false;
                for (const auto& side : m_names){
                    for (const QString& name : side){
                        here |= name.compare(from, Qt::CaseInsensitive) == 0;
                    }
                }
                if (here){
                    const double w = text_width(ui_font(14.5, 600), T("in a party"));
                    kit.icon("ok", r.right() - 34 - w - 16, y, 16, NEW_OK, 2.8);
                    kit.text(T("in a party"), r.right() - 24, y, 14.5, 600, NEW_OK, Qt::AlignRight);
                }
                y += 30;
            }
        }else{
            int count = 0;
            for (bool on : m_ticked){
                count += on;
            }
            kit.text(count == 0 ? T("Tap the Pokémon to trade") : count == 1 ? T("1 Pokémon of each Switch") : T("%1 Pokémon of each Switch").arg(count), x, r.top() + 30, 20, 600, s.tx);
            kit.para(m_mode == "for-good"
                    ? T("Tap their places above. The same places of both parties are traded. The games save by themselves: a trade for good cannot be undone.")
                    : T("Tap their places above. The same places of both parties are traded, there and back."),
                x, r.top() + 48, r.width() - 48, 16, s.mut, 22, 5);
        }
        const double by = r.bottom() - 72;
        if (runs){
            const bool busy = m_run == RunState::RUNNING;
            kit.button("start", m_run == RunState::STOPPING ? T("Stops...") : T("Stop"), QRectF(r.right() - 24 - 130, by, 130, 52), Press::RED, "stop", busy);
            kit.text(m_stage <= LOOKING ? T("Goes to the trading room") : m_stage == LINKED ? T("Reads the two parties") : T("Trades, one moment"), x, by + 26, 18, 600, s.tx, Qt::AlignLeft, r.width() - 200);
        }else if (m_stage == DONE && m_result.isEmpty()){
            const QString words = m_evolved.empty() ? T("%1 trades, both games saved").arg(m_trades) : T("%1 evolved, both games saved").arg((int)m_evolved.size());
            kit.box(QRectF(x, by, r.width() - 48 - 62, 52), 13, NEW_OK);
            kit.icon("ok", x + 28, by + 26, 20, NEW_ON_BLUE, 3);
            kit.text(words, x + 50, by + 26, 17, 600, NEW_ON_BLUE, Qt::AlignLeft, r.width() - 170);
            kit.button("start", QString(), QRectF(r.right() - 24 - 52, by, 52, 52), Press::PLAIN, "play");
        }else if (!blocked.isEmpty()){
            kit.para(blocked, x, by + 2, r.width() - 48, 16, NEW_WARN, 22, 2);
        }else{
            const bool ready = m_test || (m_board_chosen[1] && m_picture_chosen[1]);
            if (ready){
                kit.button("start", T("Start trading"), QRectF(x, by, r.width() - 48 - 62, 52), Press::BLUE, "play");
                kit.button("trade-gear", QString(), QRectF(r.right() - 24 - 52, by, 52, 52), Press::PLAIN, "gear");
            }else{
                kit.button("trade-gear", T("Choose boards and pictures"), QRectF(x, by, r.width() - 48, 52), Press::BLUE, "gear");
            }
        }
    }

    const bool m_test;
    QString m_mode = "pokedex";
    bool m_ticked[6] = {};
    std::vector<TradeCollection::GameList> m_lists;
    bool m_list_open = false;
    size_t m_list = 0;
    double m_list_scroll = 0;
    double m_list_most = 0;
    bool m_board_chosen[2] = {};
    bool m_picture_chosen[2] = {};
    QImage m_other;
    double m_other_wait = 0;
    double m_pulse = 0;
    double m_throw = -10;
    quint64 m_trade_serial = 0;
    bool m_ran = false;
    int m_stage = WAITING;
    int m_pair = 0;
    int m_pairs = 0;
    int m_trades = 0;
    int m_now[2] = {-1, -1};
    std::set<std::pair<int, int>> m_evolved;
    QString m_names[2][6];
    QString m_result;
};



//  ---------------------------------------------------------------------
//  Devices: from the console to this computer, one chain each
//  ---------------------------------------------------------------------

//  Every console has a chain: console, board, capture card, this PC. What is
//  green works, what is grey is not there (yet).
class DevicesRoom : public Room{
public:
    explicit DevicesRoom(Canvas& canvas)
        : m_canvas(&canvas)
    {}
    virtual ~DevicesRoom() override{
        drop_edit();
    }

    virtual const char* name() const override{
        return "devices";
    }
    virtual const char* arm() const override{
        return "devices";
    }
    virtual QString first_focus() const override{
        return "dev-new";
    }
    virtual double calm_interval() const override{
        return 0.5;
    }
    virtual void step(double dt) override{
        Room::step(dt);
        auto count_down = [dt](QString& what, double& left){
            if (!what.isEmpty() && (left -= dt) <= 0){
                what.clear();
            }
        };
        count_down(m_sure, m_sure_left);
        count_down(m_waits, m_waits_left);
        count_down(m_failed, m_failed_left);
        const double most = max_scroll();
        m_scroll = std::min(m_scroll, most);
        m_shown += (m_scroll - m_shown) * std::min(1.0, dt * 14);
        place_edit();
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        (void)at;
        m_scroll = std::clamp(m_scroll - delta * 0.9, 0.0, max_scroll());
        return true;
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_room("now");
    }
    virtual QString state() const override{
        return "devices=" + QString::number(m_canvas->installations().size()) + ";sure=" + m_sure;
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        const SetupRequest& request = canvas.request();
        end_rename(true);
        const QString which = id.section(':', 1);
        if (id == "dev-new"){
            //  Its own place with its own settings, and the setup in it.
            const QString made = request.instance_create ? request.instance_create() : canvas.create_installation();
            if (!made.isEmpty()){
                m_waits = made;
                m_waits_left = 30;
            }
        }else if (id == "dev-guide"){
            canvas.open_guide(QString());
        }else if (id == "dev-buttons"){
            if (canvas.app().buttons){
                canvas.app().buttons();
            }
        }else if (id.startsWith("dev-open:")){
            m_waits = which;
            m_waits_left = 30;
            canvas.open_console(which, "games");
        }else if (id.startsWith("dev-setup:")){
            canvas.open_console(which, "setup");
        }else if (id.startsWith("dev-name:")){
            begin_rename(which);
        }else if (id.startsWith("dev-start:")){
            const int index = index_of(which);
            if (index >= 0){
                canvas.set_installation_at_start(which, !canvas.installations()[(size_t)index].at_start);
            }
        }else if (id.startsWith("dev-stop:")){
            canvas.stop_console(which);
        }else if (id.startsWith("dev-close:") || id.startsWith("dev-remove:")){
            if (m_sure != id){
                m_sure = id;
                m_sure_left = 4;
                return;
            }
            m_sure.clear();
            if (id.startsWith("dev-close:")){
                //  It was there: it is not on its way any more.
                m_waits.clear();
                canvas.close_installation(which);
            }else if (!canvas.remove_installation(which)){
                m_failed = which;
                m_failed_left = 8;
            }
        }
    }
    //  Close and Remove ask first. A double click by accident is not the answer:
    //  that takes a click of its own.
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        (void)canvas;
        (void)id;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        kit.title(T("Devices"));
        const QString add = T("New console");
        const double w = Kit::button_w(add, true) + 10;
        kit.button("dev-new", add, QRectF(1296 - w, 28, w, 50), Press::BLUE, "plus");
        const double gw = Kit::button_w(T("Buttons"), true);
        kit.button("dev-buttons", T("Buttons"), QRectF(1296 - w - 12 - gw, 31, gw, 44), Press::PLAIN, "pad", canvas.test_mode() || (bool)canvas.app().buttons);
        const double hw = Kit::button_w(T("Compare the consoles"), false);
        kit.button("dev-guide", T("Compare the consoles"), QRectF(1296 - w - 24 - gw - hw, 31, hw, 44), Press::EMPTY);

        const QRectF view(36, 100, 1260, 776);
        kit.p.save();
        kit.p.setClipRect(QRectF(20, 92, 1296, 800), Qt::IntersectClip);
        canvas.set_hit_clip(Kit::on_canvas(QRectF(20, 92, 1296, 800)));
        const std::vector<InstanceInfo>& all = canvas.installations();
        double y = view.top() - m_shown;
        for (const InstanceInfo& info : all){
            if (y + CHAIN > view.top() - 20 && y < view.bottom() + 20){
                paint_chain(canvas, kit, info, QRectF(view.left(), y, view.width(), CHAIN));
            }
            y += CHAIN + 18;
        }
        if (all.empty()){
            dashed_tile(kit, canvas, "dev-new", QRectF(view.left(), y, view.width(), CHAIN), "plus", T("New console"),
                T("Pick your console. The program shows step by step what goes where."));
        }
        canvas.set_hit_clip(QRectF());
        kit.p.restore();
        if (max_scroll() > 1){
            const double part = view.height() / (view.height() + max_scroll());
            kit.box(QRectF(1308, view.top() + (view.height() * (1 - part)) * m_shown / max_scroll(), 5, view.height() * part), 2.5, kit.s.dim);
        }
    }

private:
    static constexpr double CHAIN = 228;

    double max_scroll() const{
        return std::max(0.0, (double)m_canvas->installations().size() * (CHAIN + 18) - 18 - 776);
    }
    int index_of(const QString& id) const{
        const std::vector<InstanceInfo>& all = m_canvas->installations();
        for (size_t c = 0; c < all.size(); c++){
            if (all[c].id == id){
                return (int)c;
            }
        }
        return -1;
    }
    //  A console that needs no board and no card (its picture and its buttons
    //  go over the cable or the network, or it plays on this computer).
    static bool needs_board(const QString& console){
        return console != "mobile" && console != "mgba" && console != "wiiu" && console != "vita" && console != "3ds";
    }
    static bool needs_card(const QString& console){
        return needs_board(console) && console != "psremote" && console != "xboxremote" && console != "steam";
    }

    void paint_chain(Canvas& canvas, Kit& kit, const InstanceInfo& info, const QRectF& r){
        const Skin& s = kit.s;
        kit.box(r, 18, s.panel);
        const QString console = play_text(info, "console");
        const bool live = info.running && !info.closing;
        //  The head: its light, its name and what it does.
        const double hy = r.top() + 32;
        kit.p.setPen(Qt::NoPen);
        kit.p.setBrush(light_of(info));
        kit.p.drawEllipse(QPointF(r.left() + 28, hy), 6, 6);
        const bool typed = m_edit != nullptr && m_rename_id == info.id;
        double x = r.left() + 46;
        if (!typed){
            x += kit.text(instance_name_text(info), x, hy, 21, 600, s.tx, Qt::AlignLeft, 330) + 12;
            const QRectF pencil(x, hy - 17, 34, 34);
            const bool over = kit.hit("dev-name:" + info.id, pencil);
            kit.icon("pencil", pencil.center().x(), pencil.center().y(), 17, over ? s.tx : s.dim, 2);
            kit.focus("dev-name:" + info.id, pencil, 10);
            x += 46;
        }else{
            x += 340;
        }
        QString doing = instance_state_text(info);
        QColor color = s.mut;
        if (!play_text(info, "error").isEmpty()){
            const QString error = play_text(info, "error");
            doing = error_in_words(error);
            color = phone_waits_for_person(error) ? NEW_WARN : NEW_BAD;
        }else if (plays_now(info) && !info.title.isEmpty()){
            doing = info.title;
        }
        if (m_failed == info.id){
            doing = T("Not removed: a file of it is in use. Try again in a moment.");
            color = NEW_WARN;
        }else if (m_waits == info.id && !live){
            doing = T("Starting...");
        }else if (live && !info.main && m_sure == "dev-close:" + info.id){
            doing = T("Once closed, you can remove it here.");
        }

        //  Its buttons, from the right.
        double bx = r.right() - 20;
        auto button = [&](const QString& id, const QString& words, Press kind, const QString& icon, bool enabled = true){
            const double w = words.isEmpty() ? 42 : Kit::button_w(words, !icon.isEmpty(), 16);
            bx -= w;
            kit.button(id, words, QRectF(bx, hy - 20, w, 40), kind, icon, enabled, 16);
            bx -= 8;
        };
        if (live){
            button("dev-open:" + info.id, T("Show"), Press::PLAIN, QString());
            const QString close = "dev-close:" + info.id;
            button(close, m_sure == close ? T("Really close?") : T("Close"), m_sure == close ? Press::RED : Press::EMPTY, QString());
            //  Its program stops, and it stays open.
            if (plays_now(info)){
                const bool stops = canvas.console_stops(info);
                button("dev-stop:" + info.id, stops ? T("Stops...") : T("Stop"), Press::RED, "stop", !stops);
            }
        }else{
            button("dev-open:" + info.id, info.starting || m_waits == info.id ? T("Starting...") : T("Open"), Press::BLUE, "play", !info.starting && m_waits != info.id && !info.closing);
            const QString remove = "dev-remove:" + info.id;
            if (!info.main){
                button(remove, m_sure == remove ? T("Really remove?") : T("Remove"), m_sure == remove ? Press::RED : Press::EMPTY, QString());
            }
        }

        //  The chain.
        struct Node{
            QString icon;
            QString words;
            QString more;
            QColor color;
        };
        std::vector<Node> nodes;
        const bool known = !console.isEmpty();
        nodes.push_back({machine_icon(known ? console : QString("switch")), known ? console_display_name(console) : T("Console"),
            known ? QString() : T("not chosen yet"), live ? NEW_OK : s.dim});
        if (!known || needs_board(console)){
            const bool open = info.board_open;
            const QString found = live ? play_text(info, "board") : QString();
            nodes.push_back({"m-board", T("Board"), !found.isEmpty() ? found : info.board_port.isEmpty() ? T("none yet") : open ? info.board_port : T("%1, last time").arg(info.board_port),
                open ? NEW_OK : s.dim});
        }
        if (!known || needs_card(console)){
            const QString card = play_text(info, "card");
            const double fps = play_number(info, "fps", 0);
            const QString last = play_text(info, "card_last");
            nodes.push_back({"m-card", T("Capture card"), !card.isEmpty() ? card : fps > 0 ? T("%1 pictures a second").arg(fps, 0, 'f', 0)
                : live ? T("no picture") : last.isEmpty() ? T("none yet") : T("%1, last time").arg(last),
                fps > 0 ? NEW_OK : s.dim});
        }
        nodes.push_back({"m-pc", T("This PC"), usage_line_text(info.cpu, info.memory), live ? NEW_OK : s.dim});
        std::vector<double> at;
        switch (nodes.size()){
        case 2:     at = {150, 1130}; break;
        case 3:     at = {150, 640, 1130}; break;
        default:    at = {150, 480, 810, 1130}; break;
        }
        const double cy = r.top() + 118;
        for (size_t c = 0; c + 1 < nodes.size(); c++){
            const double x0 = r.left() + at[c] + 74;
            const double x1 = r.left() + at[c + 1] - 74;
            const bool good = nodes[c].color == NEW_OK && nodes[c + 1].color == NEW_OK;
            kit.p.setPen(QPen(good ? NEW_OK : s.line, 3, good ? Qt::SolidLine : Qt::DashLine, Qt::RoundCap));
            kit.p.drawLine(QPointF(x0, cy), QPointF(x1, cy));
            if (good && plays_now(info)){
                //  Something goes over it: the buttons one way, the picture the other.
                const double p = std::fmod(m_clock * 0.35 + (double)c * 0.3, 1.0);
                kit.p.setPen(Qt::NoPen);
                kit.p.setBrush(NEW_OK);
                kit.p.drawEllipse(QPointF(x0 + (x1 - x0) * p, cy), 5, 5);
            }
        }
        for (size_t c = 0; c < nodes.size(); c++){
            const double nx = r.left() + at[c];
            kit.icon(nodes[c].icon, nx, cy, 92, nodes[c].color == NEW_OK ? s.tx : s.dim, 2.2);
            kit.text(nodes[c].words, nx, r.top() + 176, 17, 600, s.tx, Qt::AlignHCenter, 280);
            kit.text(nodes[c].more, nx, r.top() + 199, 15, 500, s.mut, Qt::AlignHCenter, 280);
        }
        //  Open with the program.
        if (!info.main || info.at_start){
            const QString id = "dev-start:" + info.id;
            const QString words = T("Open at start");
            const double tw = text_width(ui_font(15, 500), words);
            if (bx - r.left() > 900 - 60){
                kit.text(words, bx - tw - 62, hy, 15, 500, s.mut);
                kit.toggle(id, bx - 54, hy, info.at_start);
                bx -= tw + 62;
            }
        }
        kit.text(doing, x, hy + 1, 16, 500, color, Qt::AlignLeft, std::clamp(bx - 16 - x, 60.0, 400.0));
    }

    //  ---- its name

    void begin_rename(const QString& id){
        const int index = index_of(id);
        if (index < 0){
            return;
        }
        m_rename_id = id;
        m_rename_was = m_canvas->installations()[(size_t)index].name;
        NameEdit* edit = new NameEdit(m_canvas);
        edit->setMaxLength(INSTANCE_NAME_LENGTH);
        edit->setPlaceholderText(T("Installation %1").arg(id));
        edit->setText(m_rename_was);
        edit->selectAll();
        edit->on_done = [this](bool keep){
            end_rename(keep);
        };
        m_edit = edit;
        place_edit();
        edit->show();
        edit->raise();
        edit->setFocus();
    }
    void place_edit(){
        if (m_edit == nullptr){
            return;
        }
        const int index = index_of(m_rename_id);
        if (index < 0){
            end_rename(false);
            return;
        }
        const double y = 100 - m_shown + index * (CHAIN + 18);
        const QRect geometry = m_canvas->window_rect(Kit::on_canvas(QRectF(78, y + 12, 320, 40)));
        if (m_edit->geometry() != geometry){
            m_edit->setGeometry(geometry);
            QFont font = m_edit->font();
            font.setPixelSize(std::max(11, (int)std::lround(geometry.height() * 0.5)));
            m_edit->setFont(font);
        }
        const bool visible = m_canvas->page_fade() >= 0.98 && y > 60 && y < 860;
        if (m_edit->isVisible() != visible){
            m_edit->setVisible(visible);
            if (visible){
                m_edit->setFocus();
            }
        }
    }
    void end_rename(bool keep){
        if (m_edit == nullptr){
            return;
        }
        const QString id = m_rename_id;
        const QString typed = m_edit->text();
        const QString was = m_rename_was;
        drop_edit();
        if (keep && clean_instance_name(typed) != clean_instance_name(was)){
            m_canvas->rename_installation(id, typed);
        }
        m_canvas->setFocus();
    }
    void drop_edit(){
        m_rename_id.clear();
        if (m_edit != nullptr){
            m_edit->on_done = nullptr;
            m_edit->hide();
            m_edit->deleteLater();
            m_edit = nullptr;
        }
    }

    Canvas* m_canvas;
    NameEdit* m_edit = nullptr;
    QString m_rename_id;
    QString m_rename_was;
    QString m_sure;                 //  the button that asks "Really?"
    double m_sure_left = 0;
    QString m_waits;                //  the console that is on its way
    double m_waits_left = 0;
    QString m_failed;
    double m_failed_left = 0;
    double m_scroll = 0;
    double m_shown = 0;
};


//  Which console? The first step of the setup, and of a new console.
class ConsoleRoom : public Room{
public:
    explicit ConsoleRoom(Canvas& canvas){
        m_again = canvas.console_again();
        QString kept = canvas.request().console_code;
        if (canvas.result().console_chosen){
            kept = canvas.result().console_code;
        }
        for (int c = 0; c < CONSOLE_COUNT; c++){
            if (CONSOLES[c].supported && kept == CONSOLES[c].code){
                m_selected = c;
            }
        }
        canvas.set_focus_id(m_selected >= 0 ? QString("continue") : QString("console:0"));
    }
    virtual const char* name() const override{
        return "console";
    }
    virtual const char* arm() const override{
        return "devices";
    }
    virtual QString state() const override{
        return QString("selected=") + (m_selected >= 0 ? CONSOLES[m_selected].code : "")
            + (m_selected >= 0 && CONSOLES[m_selected].phone_usb ? "-usb" : "");
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        const Skin& s = kit.s;
        kit.title(T("Which console do you use?"), 900);
        const QString guide = T("Compare the consoles");
        const double gw = Kit::button_w(guide, false);
        kit.button("compare", guide, QRectF(1296 - gw, 31, gw, 44), Press::PLAIN);
        if (m_again){
            //  Not a second console: this one changes (1 January 2027: a phone's
            //  installation became a 3DS, for a look at the games of the 3DS).
            const QString add = T("New console");
            const double aw = Kit::button_w(add, true);
            kit.button("console-new", add, QRectF(1296 - gw - 12 - aw, 31, aw, 44), Press::PLAIN, "plus");
            QString own = T("This installation");
            for (const InstanceInfo& info : canvas.installations()){
                if (info.id == canvas.own_id()){
                    own = instance_name_text(info);
                }
            }
            kit.para(T("%1 changes to the console you pick here. For a console next to it, press New console.").arg(own), 36, 92, 1260, 18, s.mut, 24, 1);
        }else{
            kit.para(T("Pick the console you want to control. Next comes, step by step, what goes where."), 36, 92, 1100, 18, s.mut, 24, 1);
        }
        for (int c = 0; c < CONSOLE_COUNT; c++){
            const QRectF r = tile(c);
            const QString id = "console:" + QString::number(c);
            const bool on = c == m_selected;
            const bool over = kit.hit(id, r, CONSOLES[c].supported);
            kit.box(r, 18, over && !on ? s.ctl : s.panel, on ? NEW_BLUE : QColor(), 2.8);
            //  (Four rows of tiles are lower than three: the icon stays under the word "experimental".)
            const bool low = r.height() < 180;
            kit.icon(machine_icon(CONSOLES[c].code), r.center().x(), r.top() + (low ? 53 : 64), low ? 50 : 76, on ? NEW_BLUE : s.tx, 2.2);
            const bool fits = text_width(ui_font(17, 600), CONSOLES[c].name) <= r.width() - 20;
            kit.text(CONSOLES[c].name, r.center().x(), r.top() + (low ? 92 : 114), fits ? 17 : 13.5, 600, s.tx, Qt::AlignHCenter, r.width() - (fits ? 20 : 10));
            double y = r.top() + (low ? 110 : 136);
            const QFont font = ui_font(13.5, 500);
            QStringList lines = wrap_text(font, T(CONSOLES[c].note), r.width() - 24);
            if (lines.size() > 2){
                lines[1] = QFontMetricsF(font).elidedText(lines[1] + " " + lines[2], Qt::ElideRight, r.width() - 18);
            }
            for (int k = 0; k < (int)lines.size() && k < 2; k++){
                kit.text(lines[k], r.center().x(), y + 6, 13.5, 500, s.mut, Qt::AlignHCenter, r.width() - 16);
                y += 18;
            }
            //  Only the Switch and the phone have been used for real.
            if (c > 2){
                const QString words = T("experimental");
                const double w = text_width(ui_font(12, 600), words) + 14;
                kit.box(QRectF(r.right() - w - 8, r.top() + 8, w, 20), 7, with_alpha(NEW_WARN, 0.16));
                kit.text(words, r.right() - 8 - w / 2, r.top() + 18, 12, 600, NEW_WARN, Qt::AlignHCenter);
            }
            kit.focus(id, r, 18);
        }
        const QString back = m_again ? T("Back to the games") : T("Skip setup");
        kit.button(m_again ? "back" : "skip", back, QRectF(36, 818, Kit::button_w(back, m_again), 48), Press::EMPTY, m_again ? "back" : "");
        const QString go = T("Continue");
        const double w = Kit::button_w(go, true) + 30;
        if (m_selected >= 0){
            kit.text(CONSOLES[m_selected].name, 1296 - w - 20, 842, 18, 600, s.mut, Qt::AlignRight, 500);
        }
        kit.button("continue", go, QRectF(1296 - w, 816, w, 52), Press::BLUE, "forward", m_selected >= 0);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("console:")){
            const int index = id.mid(8).toInt();
            if (index >= 0 && index < CONSOLE_COUNT && CONSOLES[index].supported){
                m_selected = index;
                canvas.set_focus_id("continue");
            }
        }else if (id == "continue"){
            proceed(canvas);
        }else if (id == "compare"){
            canvas.open_guide(m_selected >= 0 ? QString(CONSOLES[m_selected].code) : QString());
        }else if (id == "console-new"){
            //  As on Devices: an installation of its own, with its own setup.
            const SetupRequest& request = canvas.request();
            const QString made = request.instance_create ? request.instance_create() : canvas.create_installation();
            if (!made.isEmpty()){
                canvas.leave_console_again();
            }
        }else if (id == "back"){
            canvas.leave_console_again();
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.end_installation();
        }
    }
    //  A console double-clicked: the first click picked it, the second goes on, as Continue does.
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("console:") && id.mid(8).toInt() == m_selected){
            proceed(canvas);
        }
    }
    virtual void enter_pressed(Canvas& canvas) override{
        proceed(canvas);
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (m_again){
            canvas.leave_console_again();
        }
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        const int now = canvas.focus_id().startsWith("console:") ? canvas.focus_id().mid(8).toInt() : -1;
        int step = 0;
        switch (event.key()){
        case Qt::Key_Left:  step = -1; break;
        case Qt::Key_Right: step = 1; break;
        case Qt::Key_Up:    step = -COLUMNS; break;
        case Qt::Key_Down:  step = COLUMNS; break;
        default:            return false;
        }
        const int next = now < 0 ? std::max(0, m_selected) : now + step;
        if (next >= 0 && next < CONSOLE_COUNT){
            canvas.set_focus_id("console:" + QString::number(next));
        }
        return true;
    }

private:
    static constexpr int COLUMNS = 6;
    static QRectF tile(int index){
        const int rows = (CONSOLE_COUNT + COLUMNS - 1) / COLUMNS;
        const double w = (1260 - (COLUMNS - 1) * 16) / (double)COLUMNS;
        const double h = std::min(200.0, (668 - (rows - 1) * 16) / (double)rows);
        return QRectF(36 + (index % COLUMNS) * (w + 16), 130 + (index / COLUMNS) * (h + 16), w, h);
    }
    void proceed(Canvas& canvas){
        if (m_selected < 0){
            return;
        }
        canvas.result().console_chosen = true;
        canvas.result().console_code = CONSOLES[m_selected].code;
        canvas.result().mobile_usb = CONSOLES[m_selected].phone_usb;
        canvas.app_console_chosen(QString::fromLatin1(CONSOLES[m_selected].code));
        canvas.end_console();
    }

    bool m_again = false;
    int m_selected = -1;
};



//  ---------------------------------------------------------------------
//  Runs: what was played, what went wrong, and how the PC does
//  ---------------------------------------------------------------------

class RunsRoom : public Room{
public:
    explicit RunsRoom(Canvas& canvas)
        : m_test(canvas.test_mode())
    {
        read();
    }
    virtual const char* name() const override{
        return "runs";
    }
    virtual const char* arm() const override{
        return "runs";
    }
    virtual QString first_focus() const override{
        return "span:" + m_span;
    }
    virtual double calm_interval() const override{
        return 1.0;
    }
    virtual void step(double dt) override{
        Room::step(dt);
        m_wait += dt;
        if (m_wait > 10){
            m_wait = 0;
            read();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_room("now");
    }
    virtual QString state() const override{
        return "span=" + m_span + ";runs=" + QString::number(m_runs.size()) +
            ";wrong=" + QString::number(m_scroll) + "-" + QString::number(m_wrong_end) + "/" + QString::number(m_wrong_rows) +
            ";inside=" + (m_wrong_bottom <= WRONG.bottom() - 12 ? "1" : "0");
    }
    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("span:")){
            m_span = id.mid(5);
            m_scroll = 0;
        }else if (id == "all-runs" && canvas.app().runs){
            canvas.app().runs();
        }
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        const QRectF wrong = Kit::on_canvas(WRONG);
        if (!wrong.contains(at)){
            return false;
        }
        m_scroll = std::clamp(m_scroll - (delta > 0 ? 1 : -1), 0, m_wrong_last);
        return true;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        const Skin& s = kit.s;
        const double w = kit.title(T("Runs"));
        kit.segment({{"span:day", T("Today")}, {"span:week", T("7 days")}, {"span:all", T("All")}}, "span:" + m_span, 36 + w + 28, 30);
        const QString list = T("The whole list");
        const double lw = Kit::button_w(list, false);
        kit.button("all-runs", list, QRectF(1296 - lw, 31, lw, 44), Press::PLAIN, QString(), m_test || (bool)canvas.app().runs);

        //  The totals.
        const int64_t since = begin();
        const RunStats::Totals sum = RunStats::totals(m_runs, since);
        const std::vector<std::pair<QString, QString>> numbers{
            {QString::number((qulonglong)sum.runs), T("runs")},
            {QString("%1").arg((double)sum.ran_ms / 3600000.0, 0, 'f', sum.ran_ms >= 36000000 ? 0 : 1), T("hours played")},
            {QString::number(sum.badges), T("badges")},
            {QString::number((qulonglong)sum.shinies), T("shinies")},
            {QString::number((qulonglong)sum.resets), T("resets")},
            {QString::number((qulonglong)(sum.failed + sum.missed)), T("went wrong")},
        };
        double x = 36;
        for (size_t c = 0; c < numbers.size(); c++){
            const double nw = kit.head(numbers[c].first, x, 144, 58, c + 1 == numbers.size() && sum.failed + sum.missed > 0 ? NEW_BAD : s.tx);
            kit.text(numbers[c].second, x + 2, 186, 16, 500, s.mut);
            x += std::max(nw, text_width(ui_font(16, 500), numbers[c].second)) + 62;
        }
        paint_time(canvas, kit, since);
        paint_wrong(kit, since);
        paint_health(canvas, kit);
    }

private:
    const QRectF TIME{36, 214, 1260, 308};
    const QRectF WRONG{36, 540, 760, 328};
    const QRectF HEALTH{814, 540, 482, 328};

    void read(){
        if (m_test){
            sample();
            return;
        }
        m_runs = RunStats::read_runs(RunStats::runs_path());
    }
    void sample(){
        if (!m_runs.empty()){
            return;
        }
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        auto add = [&](double ago_h, double ran_h, const char* program, const char* where, const char* which, RunStats::End end, const char* why, uint64_t shinies, int badges){
            RunStats::Run run;
            run.ended = now - (int64_t)(ago_h * 3600000);
            run.ran_ms = (int64_t)(ran_h * 3600000);
            run.program = program;
            run.installation = which;
            run.end = end;
            run.reason = why;
            run.where = where;
            run.shinies = shinies;
            run.badges_won = badges;
            m_runs.push_back(run);
        };
        //  (Long ones, as Scarlet and Violet gives them.)
        const char* const LONG = "Auto Story checkpoint failed 3 times in a row with the same error.\n"
            "Checkpoint:: 021 - 10: West of Mesagoza. Start point: Pokemon Center.\n"
            "Make sure you selected the correct Start Point, and your character is in the exactly correct starting position.";
        add(12.75, 0.2, "Pokemon SV: Auto Story", "West of Mesagoza", "2", RunStats::End::FAILED, LONG, 0, 0);
        add(12.5, 0.2, "Pokemon SV: Auto Story", "West of Mesagoza", "2", RunStats::End::FAILED, LONG, 0, 0);
        add(12.25, 0.2, "Pokemon SV: Auto Story", "West of Mesagoza", "2", RunStats::End::FAILED, LONG, 0, 0);
        add(9.2, 5.1, "Pokemon FRLG: Auto Story", "Mt. Moon", "", RunStats::End::FAILED, "The player did not reach the ladder in five minutes.", 0, 1);
        add(3.9, 5.2, "Pokemon FRLG: Auto Story", "Cerulean City", "", RunStats::End::STOPPED, "", 0, 1);
        add(6.0, 6.1, "Pokemon SV: Shiny Hunt - Area Zero Platform", "", "2", RunStats::End::FINISHED, "", 2, 0);
        add(5.3, 0.6, "Pokemon SV: Egg Autonomous", "", "2", RunStats::End::MISSED, "The box is full: the last eggs were not put away.", 1, 0);
        add(5.0, 2.2, "Android phone: AI Plays - Any Game", "", "4", RunStats::End::FINISHED, "", 0, 0);
        add(1.2, 2.6, "Android phone: AI Plays - Any Game", "", "4", RunStats::End::STOPPED, "", 0, 0);
    }
    int64_t begin() const{
        if (m_span == "all"){
            return 0;
        }
        const QDateTime midnight = QDate::currentDate().startOfDay();
        return (m_test ? QDateTime::currentDateTime().addSecs(-13 * 3600) : m_span == "week" ? midnight.addDays(-6) : midnight).toMSecsSinceEpoch();
    }
    static QColor color_of(const RunStats::Run& run){
        if (run.end == RunStats::End::FAILED){
            return NEW_BAD;
        }
        return QString::fromStdString(run.program).contains("AI Plays") ? NEW_AI : NEW_BLUE;
    }

    //  A line for each console, and on it a block for each run.
    void paint_time(Canvas& canvas, Kit& kit, int64_t since){
        const Skin& s = kit.s;
        kit.box(TIME, 18, s.panel);
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        int64_t from = since;
        if (from == 0){
            from = m_runs.empty() ? now - 86400000 : m_runs.front().ended - m_runs.front().ran_ms;
        }
        const double x0 = TIME.left() + 210;
        const double x1 = TIME.right() - 26;
        auto place = [&](int64_t at){
            return x0 + (x1 - x0) * clamp01((double)(at - from) / (double)std::max<int64_t>(1, now - from));
        };
        //  The hours, or the days.
        const bool days = now - from > 30 * 3600000ll;
        QDateTime tick = QDateTime::fromMSecsSinceEpoch(from);
        const int steps = 7;
        int64_t each = (now - from) / steps;
        const int64_t unit = days ? 86400000ll : 3600000ll;
        each = std::max(unit, (each + unit - 1) / unit * unit);
        tick = days ? tick.date().addDays(1).startOfDay() : QDateTime(tick.date(), QTime(tick.time().hour(), 0)).addSecs(3600);
        for (int64_t at = tick.toMSecsSinceEpoch(); at < now; at += each){
            const double x = place(at);
            kit.line(x, TIME.top() + 48, x, TIME.bottom() - 20, s.line, 1);
            const QDateTime when = QDateTime::fromMSecsSinceEpoch(at);
            kit.text(days ? when.toString("d MMM") : when.toString("HH:mm"), x, TIME.top() + 28, 14, 500, s.mut, Qt::AlignHCenter);
        }
        //  The consoles: those with runs, then those that play now.
        std::vector<QString> rows;
        auto row_of = [&](const QString& id){
            const QString key = id.isEmpty() ? QString("1") : id;
            for (size_t c = 0; c < rows.size(); c++){
                if (rows[c] == key){
                    return (int)c;
                }
            }
            rows.push_back(key);
            return (int)rows.size() - 1;
        };
        const std::vector<InstanceInfo>& all = canvas.installations();
        for (const InstanceInfo& info : all){
            row_of(info.id);
        }
        for (const RunStats::Run& run : m_runs){
            if (run.ended >= from){
                row_of(QString::fromStdString(run.installation));
            }
        }
        if (rows.size() > 5){
            rows.resize(5);
        }
        const double top = TIME.top() + 54;
        const double height = std::min(56.0, (TIME.height() - 74) / std::max<double>(1, (double)rows.size()));
        auto draw = [&](int row, int64_t begins, int64_t ends, const QColor& color, const QString& words, bool runs){
            if (row < 0 || row >= 5){
                return;
            }
            const double a = place(std::max(begins, from));
            const double b = std::max(a + 4, place(ends));
            const QRectF r(a, top + row * height + 6, b - a, height - 12);
            kit.box(r, std::min(8.0, r.width() / 2), with_alpha(color, 0.24), color, 1.4);
            if (runs){
                kit.box(QRectF(r.right() - 4, r.top(), 4, r.height()), 2, NEW_OK);
            }
            if (r.width() > 66){
                kit.text(words, r.left() + 11, r.center().y(), 14.5, 600, s.tx, Qt::AlignLeft, r.width() - 20);
            }
        };
        for (size_t c = 0; c < rows.size(); c++){
            QString name = T("Installation %1").arg(rows[c]);
            for (const InstanceInfo& info : all){
                if (info.id == rows[c]){
                    name = instance_name_text(info);
                }
            }
            kit.text(name, TIME.left() + 26, top + ((double)c + 0.5) * height, 16.5, 600, s.tx, Qt::AlignLeft, 170);
        }
        for (const RunStats::Run& run : m_runs){
            if (run.ended < from){
                continue;
            }
            const PlayTitle title = play_title(QString::fromStdString(run.program));
            const QString words = run.where.empty() ? title.program : T(run.where.c_str());
            draw(row_of(QString::fromStdString(run.installation)), run.ended - run.ran_ms, run.ended, color_of(run), words, false);
        }
        for (const InstanceInfo& info : all){
            if (plays_now(info)){
                const PlayTitle title = play_title(info.title);
                draw(row_of(info.id), now - played_ms(info), now, title.program.contains("AI Plays") ? NEW_AI : NEW_BLUE, title.program, true);
            }
        }
        if (rows.empty()){
            kit.text(T("Nothing was played yet."), TIME.center().x(), TIME.center().y(), 18, 500, s.mut, Qt::AlignHCenter);
        }
    }

    //  Why a run stopped, as a sentence: the message of a program has lines of
    //  its own, and Scarlet and Violet's a mark that its code looks for. (Runs
    //  of before 29 December 2026 have the old name of the Auto Story.)
    static QString why_of(const RunStats::Run& run){
        QString why = QString::fromStdString(run.reason).simplified();
        why.replace("Checkpoint:: ", "Checkpoint ").replace("Autostory ", "Auto Story ");
        return why.isEmpty() ? T("It stopped without saying why.") : why;
    }

    void paint_wrong(Kit& kit, int64_t since){
        const Skin& s = kit.s;
        kit.box(WRONG, 18, s.panel);
        kit.text(T("What went wrong"), WRONG.left() + 26, WRONG.top() + 30, 20, 600, s.tx);
        struct Row{
            QString when;
            QString what;
            QString why;
        };
        std::vector<Row> rows;
        for (size_t c = m_runs.size(); c-- > 0;){
            const RunStats::Run& run = m_runs[c];
            if (run.ended < since || (run.end != RunStats::End::FAILED && run.end != RunStats::End::MISSED)){
                continue;
            }
            const PlayTitle title = play_title(QString::fromStdString(run.program));
            const QDateTime when = QDateTime::fromMSecsSinceEpoch(run.ended);
            rows.push_back({
                when.date() == QDate::currentDate() ? when.toString("HH:mm") : when.toString("d MMM HH:mm"),
                run.where.empty() ? title.program : title.program + ", " + T(run.where.c_str()),
                why_of(run),
            });
        }
        m_wrong_rows = (int)rows.size();
        double y = WRONG.top() + 62;
        m_wrong_bottom = y;
        if (rows.empty()){
            m_scroll = m_wrong_last = m_wrong_end = 0;
            kit.icon("ok", WRONG.left() + 46, y + 26, 30, NEW_OK, 3);
            kit.text(m_span == "day" ? T("Nothing went wrong today.") : T("Nothing went wrong."), WRONG.left() + 78, y + 26, 18, 500, s.tx);
            return;
        }
        //  Only what fits as a whole: the last one ran out under the panel.
        const double TOP = y;
        const double BOTTOM = WRONG.bottom() - 12;
        const double ROOM = WRONG.width() - 80;
        const double GAP = 12;
        const auto height = [&](const Row& row){
            return 26 + 21.0 * std::min(2, (int)wrap_text(ui_font(15.5, 500), row.why, ROOM).size());
        };
        //  As far as it scrolls: the oldest ones fill the panel.
        m_wrong_last = m_wrong_rows - 1;
        for (double filled = height(rows.back()); m_wrong_last > 0; m_wrong_last--){
            filled += GAP + height(rows[(size_t)m_wrong_last - 1]);
            if (TOP + filled > BOTTOM){
                break;
            }
        }
        m_scroll = std::clamp(m_scroll, 0, m_wrong_last);
        m_wrong_end = m_scroll;
        for (size_t c = (size_t)m_scroll; c < rows.size() && ((int)c == m_scroll || y + height(rows[c]) <= BOTTOM); c++){
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(NEW_BAD);
            kit.p.drawEllipse(QPointF(WRONG.left() + 32, y + 12), 5, 5);
            const double w = kit.text(rows[c].when, WRONG.left() + 48, y + 12, 15, 500, s.mut);
            kit.text(rows[c].what, WRONG.left() + 60 + w, y + 12, 16.5, 600, s.tx, Qt::AlignLeft, 660 - w);
            m_wrong_bottom = kit.para(rows[c].why, WRONG.left() + 48, y + 26, ROOM, 15.5, s.mut, 21, 2);
            y = m_wrong_bottom + GAP;
            m_wrong_end = (int)c + 1;
        }
        if (m_wrong_last > 0){
            const double part = std::max(0.12, (double)(m_wrong_end - m_scroll) / m_wrong_rows);
            kit.box(QRectF(WRONG.right() - 14, TOP + (BOTTOM - TOP) * (1 - part) * m_scroll / m_wrong_last, 5, (BOTTOM - TOP) * part), 2.5, s.dim);
        }
    }

    void paint_health(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        kit.box(HEALTH, 18, s.panel);
        kit.text(T("Health of this PC"), HEALTH.left() + 26, HEALTH.top() + 30, 20, 600, s.tx);
        const InstanceUsageTotal use = instance_usage_total(canvas.installations());
        const double cpu = m_test ? 46 : use.pc_cpu;
        const double used = m_test ? 7.1 : use.pc_memory_used / 1073741824.0;
        const double total = m_test ? 11.8 : use.pc_memory_total / 1073741824.0;
        double y = HEALTH.top() + 72;
        auto meter = [&](const QString& name, const QString& words, double part){
            kit.text(name, HEALTH.left() + 26, y, 16.5, 600, s.tx);
            kit.text(words, HEALTH.right() - 26, y, 16, 500, s.mut, Qt::AlignRight);
            const QColor color = part > 0.92 ? NEW_BAD : part > 0.8 ? NEW_WARN : NEW_OK;
            kit.bar(QRectF(HEALTH.left() + 26, y + 16, HEALTH.width() - 52, 9), clamp01(part), color);
            y += 56;
        };
        if (cpu >= 0){
            meter(T("Processor"), QString("%1%").arg(cpu, 0, 'f', 0), cpu / 100);
        }
        if (total > 0 && used >= 0){
            meter(T("Memory"), T("%1 of %2 GB").arg(used, 0, 'f', 1).arg(total, 0, 'f', 1), used / total);
        }
        const QStorageInfo disk(m_test ? QString() : canvas.app_folder());
        const double free = m_test ? 142 : disk.isValid() ? (double)disk.bytesAvailable() / 1073741824.0 : -1;
        const double size = m_test ? 238 : disk.isValid() ? (double)disk.bytesTotal() / 1073741824.0 : 0;
        if (free >= 0 && size > 0){
            meter(T("Disk"), T("%1 GB free").arg(free, 0, 'f', 0), 1 - free / size);
        }
        //  What the consoles use, each in a line.
        for (const InstanceInfo& info : canvas.installations()){
            if (info.running && info.cpu >= 0 && y < HEALTH.bottom() - 18){
                kit.text(instance_name_text(info), HEALTH.left() + 26, y, 15.5, 500, s.tx, Qt::AlignLeft, 220);
                kit.text(usage_line_text(info.cpu, info.memory), HEALTH.right() - 26, y, 15, 500, s.mut, Qt::AlignRight);
                y += 25;
            }
        }
        if (cpu < 0 && total <= 0){
            kit.para(T("The numbers come as soon as a console is open."), HEALTH.left() + 26, y, HEALTH.width() - 52, 16, s.mut, 22, 2);
        }
    }

    const bool m_test;
    QString m_span = "day";
    std::vector<RunStats::Run> m_runs;
    double m_wait = 0;
    int m_scroll = 0;
    //  What went wrong: how many there are, the furthest it scrolls, and what
    //  was drawn last (up to which one, and how low).
    int m_wrong_rows = 0;
    int m_wrong_last = 0;
    int m_wrong_end = 0;
    double m_wrong_bottom = 0;
};


//  ---------------------------------------------------------------------
//  Settings: what you change now and then; the rest is behind one button
//  ---------------------------------------------------------------------

class SettingsRoom : public Room{
public:
    explicit SettingsRoom(Canvas& canvas)
        : m_test(canvas.test_mode())
        , m_canvas(canvas)
        , m_times_shown(canvas.times_shown())
    {
        look_for_update(false);
    }
    //  Whether a newer build is out is asked when the page opens, and when its
    //  window comes back on the screen with the page open.
    virtual void step(double dt) override{
        Room::step(dt);
        if (m_times_shown != m_canvas.times_shown()){
            m_times_shown = m_canvas.times_shown();
            look_for_update(false);
        }
    }
    virtual const char* name() const override{
        return "preferences";
    }
    virtual const char* arm() const override{
        return "settings";
    }
    virtual QString first_focus() const override{
        return "all-settings";
    }
    virtual double calm_interval() const override{
        return 1.0;
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_room("now");
    }
    virtual QString state() const override{
        return "";
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        GlobalSettings& settings = GlobalSettings::instance();
        auto flip = [&](BooleanCheckBoxOption& option){
            if (!m_test){
                option = !(bool)option;
                PERSISTENT_SETTINGS().write();
            }
        };
        if (id.startsWith("lang:")){
            if (!m_test){
                settings.LANGUAGE.set((UiLanguage)id.mid(5).toInt());
                PERSISTENT_SETTINGS().write();
            }
        }else if (id == "look:night" || id == "look:day"){
            if (!m_test){
                settings.THEME->set(id == "look:night" ? UiThemeMode::POCKET_NIGHT : UiThemeMode::POCKET_DAY);
                PERSISTENT_SETTINGS().write();
            }
        }else if (id == "set-resume"){
            flip(settings.RESUME_AFTER_RESTART);
        }else if (id == "set-windows"){
            flip(settings.START_WITH_WINDOWS);
        }else if (id == "set-watch"){
            flip(settings.WATCH_PAGE);
        }else if (id == "set-screen"){
            flip(settings.KEEP_SCREEN_ON);
        }else if (id == "look-update"){
            look_for_update(true);
        }else if (id == "update"){
            if (canvas.app().update_pressed){
                canvas.app().update_pressed();
            }
        }else if (id == "all-settings"){
            if (canvas.app().settings){
                canvas.app().settings();
            }
        }else if (id == "about"){
            if (canvas.app().about){
                canvas.app().about();
            }
        }
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        const Skin& s = kit.s;
        GlobalSettings& settings = GlobalSettings::instance();
        kit.title(T("Settings"));
        const bool busy = canvas.app_busy();
        const QString all = T("All settings");
        const double w = Kit::button_w(all, true);
        kit.button("all-settings", all, QRectF(1296 - w, 31, w, 44), Press::PLAIN, "gear", m_test || (!busy && (bool)canvas.app().settings));
        if (busy){
            kit.text(T("All settings open when nothing plays here."), 1296 - w - 16, 53, 15, 500, s.mut, Qt::AlignRight, 500);
        }

        //  The language.
        const QRectF lang(36, 110, 400, 472);
        kit.box(lang, 18, s.panel);
        kit.icon("globe", lang.left() + 36, lang.top() + 34, 22, s.mut, 2);
        kit.text(T("Language"), lang.left() + 58, lang.top() + 34, 20, 600, s.tx);
        size_t count = 0;
        const LanguageInfo* list = language_list(count);
        const int now = (int)(UiLanguage)settings.LANGUAGE;
        double y = lang.top() + 64;
        for (size_t c = 0; c < count && c < 8; c++){
            const QRectF row(lang.left() + 14, y, lang.width() - 28, 48);
            const QString id = "lang:" + QString::number(c);
            const bool on = (int)c == now;
            const bool over = kit.hit(id, row);
            if (on || over){
                kit.box(row, 13, on ? s.ctl : with_alpha(s.ctl, 0.45));
            }
            kit.text(QString::fromUtf8(list[c].native_name), row.left() + 20, row.center().y(), 18, on ? 600 : 500, s.tx, Qt::AlignLeft, row.width() - 70);
            if (on){
                kit.icon("ok", row.right() - 28, row.center().y(), 19, NEW_BLUE, 3);
            }
            kit.focus(id, row, 13);
            y += 50;
        }

        //  Night and Day, as they look.
        const QRectF look(456, 110, 400, 472);
        kit.box(look, 18, s.panel);
        kit.icon(skin().dark ? "moon" : "sun", look.left() + 36, look.top() + 34, 22, s.mut, 2);
        kit.text(T("Look"), look.left() + 58, look.top() + 34, 20, 600, s.tx);
        for (int c = 0; c < 2; c++){
            const bool dark = c == 0;
            const Skin& k = skin_of(dark);
            const QRectF r(look.left() + 24, look.top() + 70 + c * 200, look.width() - 48, 178);
            const QString id = dark ? "look:night" : "look:day";
            const bool on = skin().dark == dark;
            const bool over = kit.hit(id, r);
            kit.box(r, 16, k.bg, on ? NEW_BLUE : over ? s.mut : s.line, on ? 3 : 1.6);
            kit.box(QRectF(r.left() + 12, r.top() + 12, 74, r.height() - 24), 10, k.side);
            paint_logo(kit.p, QRectF(r.left() + 32, r.top() + 26, 34, 34));
            for (int n = 0; n < 3; n++){
                kit.box(QRectF(r.left() + 22, r.top() + 78 + n * 26, 54, 18), 6, k.panel);
            }
            kit.box(QRectF(r.left() + 98, r.top() + 12, 146, 100), 10, k.panel);
            kit.box(QRectF(r.left() + 254, r.top() + 12, r.width() - 266, 100), 10, k.panel);
            kit.box(QRectF(r.left() + 98, r.top() + 126, 76, 30), 10, NEW_BLUE);
            kit.text(dark ? T("Night") : T("Day"), r.right() - 18, r.bottom() - 32, 19, 600, k.tx, Qt::AlignRight);
            kit.focus(id, r, 16);
        }

        //  Updates.
        const QRectF up(876, 110, 420, 472);
        kit.box(up, 18, s.panel);
        kit.icon("down", up.left() + 36, up.top() + 34, 22, s.mut, 2.2);
        kit.text(T("Updates"), up.left() + 58, up.top() + 34, 20, 600, s.tx);
        using Look = UpdateLook::State;
        UpdateLook found;
        if (canvas.app().update_look){
            found = canvas.app().update_look();
        }else if (m_test){
            found.state = Look::NEWEST;
        }
        kit.text(T("You have"), up.left() + 26, up.top() + 84, 16, 500, s.mut);
        kit.head(
            QString::fromStdString(PROGRAM_BUILD),
            up.left() + 26, up.top() + 122, 46, s.tx, up.width() - 52
        );
        switch (found.state){
        case Look::NOT_YET:
            break;
        case Look::LOOKING:
            kit.text(T("Checking..."), up.left() + 26, up.top() + 174, 17, 500, s.mut, Qt::AlignLeft, up.width() - 52);
            break;
        case Look::NEWEST:
            kit.icon("ok", up.left() + 40, up.top() + 174, 22, NEW_OK, 3);
            kit.text(T("That is the newest one."), up.left() + 62, up.top() + 174, 17, 500, s.tx);
            break;
        case Look::NEWER:{
            kit.text(T("New: %1").arg(found.build), up.left() + 26, up.top() + 174, 18, 600, s.tx);
            const QString tip = found.skipped ? T("You chose to skip this one.") : canvas.app().update_tip ? canvas.app().update_tip() : QString();
            kit.para(tip, up.left() + 26, up.top() + 196, up.width() - 52, 15.5, s.mut, 21, 8);
            kit.button("update", T("Look at the update"), QRectF(up.left() + 26, up.bottom() - 76, up.width() - 52, 50), Press::BLUE, "down");
            break;
        }
        case Look::OWN_BUILD:
            kit.para(T("This build has no number, so there is nothing to compare."), up.left() + 26, up.top() + 164, up.width() - 52, 16, s.mut, 22, 3);
            break;
        case Look::FAILED:
            kit.icon("warn", up.left() + 38, up.top() + 174, 22, NEW_WARN, 2.2);
            kit.para(T("GitHub gave no answer, so there may be a newer one."), up.left() + 62, up.top() + 163, up.width() - 88, 16, s.tx, 22, 4);
            break;
        }
        if (found.state == Look::NEWEST || found.state == Look::FAILED){
            const QString again = T("Check for updates");
            kit.button("look-update", again, QRectF(up.left() + 26, up.bottom() - 132, Kit::button_w(again), 46), Press::PLAIN);
        }
        if (found.state != Look::NEWER){
            const QString about = T("About AIPlaysAll");
            kit.button("about", about, QRectF(up.left() + 26, up.bottom() - 74, Kit::button_w(about), 46), Press::PLAIN);
        }

        //  Four switches.
        const QRectF four(36, 602, 1260, 262);
        kit.box(four, 18, s.panel);
        struct Switch{
            QString id;
            QString name;
            QString more;
            bool on;
        };
        const Switch switches[4]{
            {"set-resume", T("Go on after a restart"), T("Windows or the program stopped: the game that played starts again."), (bool)settings.RESUME_AFTER_RESTART},
            {"set-windows", T("Start with Windows"), T("AIPlaysAll is there when the PC is."), (bool)settings.START_WITH_WINDOWS},
            {"set-watch", T("Watch in the browser"), T("The picture, the log and Stop, on a phone at home."), (bool)settings.WATCH_PAGE},
            {"set-screen", T("Keep the screen on"), T("While a program plays the PC does not go to sleep."), (bool)settings.KEEP_SCREEN_ON},
        };
        for (int c = 0; c < 4; c++){
            const double x = four.left() + 26 + (c % 2) * 620;
            const double cy = four.top() + 66 + (c / 2) * 122;
            kit.text(switches[c].name, x, cy - 14, 18, 600, s.tx, Qt::AlignLeft, 480);
            kit.para(switches[c].more, x, cy + 2, 470, 15.5, s.mut, 21, 2);
            kit.toggle(switches[c].id, x + 510, cy, switches[c].on, true);
        }
    }

private:
    void look_for_update(bool pressed){
        if (m_canvas.app().look_for_update){
            m_canvas.app().look_for_update(pressed);
        }
    }

    const bool m_test;
    Canvas& m_canvas;
    int m_times_shown;
};



//  ---------------------------------------------------------------------
//  Collection: what the player has and misses, over all games
//  ---------------------------------------------------------------------

#include "AIPlaysAll_CollectionRoom.h"



//  ---------------------------------------------------------------------
//  The bar next to the rooms: the cross, what plays, and "Say what you want"
//  ---------------------------------------------------------------------

//  Sample consoles, for the pictures of the self-check.
std::vector<InstanceInfo> sample_consoles(){
    const double now = (double)QDateTime::currentMSecsSinceEpoch();
    auto make = [now](const char* id, const char* name, const char* console, const char* state, const char* title, double hours){
        InstanceInfo info;
        info.id = id;
        info.name = name;
        info.main = info.id == "1";
        info.at_start = true;
        info.running = QString(state) != "off";
        info.state = info.running ? QString(state) : QString();
        info.title = QString::fromUtf8(title);
        info.play["console"] = console;
        info.play["since"] = now - hours * 3600000;
        if (info.running){
            info.cpu = 9;
            info.memory = 7.2e8;
        }
        return info;
    };
    std::vector<InstanceInfo> out;
    out.push_back(make("1", "Switch 1", "switch", "running", "Pokemon FireRed and LeafGreen: Auto Story", 3.4));
    out.back().play["doing"] = "Walks to the gym of Cerulean City";
    out.back().play["part"] = 9;
    out.back().play["parts"] = 31;
    out.back().play["part_name"] = "Misty";
    {
        TimeLeft::Estimate left;
        left.kind = TimeLeft::Kind::STORY;
        left.part_ms = 25 * 60000;
        left.low_ms = left.high_ms = (qint64)31 * 3600000;
        out.back().play["left"] = TimeLeft::to_json(left);
    }
    out.back().play["badges"] = 1;
    out.back().play["badges_total"] = 8;
    out.back().play["fps"] = 60;
    out.back().board_port = "COM7";
    out.back().board_open = true;
    out.push_back(make("2", "Switch 2", "switch2", "running", "Pokemon Scarlet and Violet: Egg Autonomous", 5.1));
    out.back().play["doing"] = "Egg 212, 1 shiny";
    {
        TimeLeft::Estimate left;
        left.kind = TimeLeft::Kind::ENDS;
        left.low_ms = left.high_ms = 45 * 60000;
        out.back().play["left"] = TimeLeft::to_json(left);
    }
    out.back().play["fps"] = 60;
    out.back().board_port = "COM8";
    out.back().board_open = true;
    out.push_back(make("4", "Phone", "mobile", "running", "Android phone: AI Plays - Any Game", 1.2));
    out.back().play["doing"] = "Opens the daily missions";
    out.push_back(make("5", "GameCube", "gamecube", "off", "", 0));
    out.back().board_port = "COM9";
    return out;
}

void Canvas::refresh_consoles(double dt){
    m_consoles_wait += dt;
    const bool covered = m_request.overview_covered && m_request.overview_covered() && !is_test_run();
    if (m_consoles_wait < (covered ? 10.0 : 1.0) && !m_consoles.empty()){
        return;
    }
    m_consoles_wait = 0;
    std::vector<InstanceInfo> fresh;
    if (m_test_mode){
        //  (A test may have consoles of its own.)
        fresh = m_request.instance_list ? m_request.instance_list() : fresh;
        if (fresh.empty()){
            fresh = sample_consoles();
        }
        for (size_t c = 0; c < fresh.size(); c++){
            if (fresh[c].state == "running"){
                fresh[c].picture = game_picture(play_title(fresh[c].title).game).toImage();
            }
        }
    }else if (m_request.instance_list){
        fresh = m_request.instance_list();
    }else{
        fresh = InstanceRegistry(shared_base_path()).list(QDateTime::currentMSecsSinceEpoch(), true);
    }
    //  This one knows itself better than its file does.
    const QString own = own_id();
    for (InstanceInfo& info : fresh){
        if (!m_test_mode && info.id == own){
            const PlayNow now = play_now();
            info.play = play_report(now);
            info.running = true;
            info.state = now.on ? QString("running") : QString("games");
            info.title = now.on ? now.game + ": " + now.program : QString();
        }
        //  Closed here a moment ago: only the window around the consoles knows
        //  by itself that it is closing.
        const auto closes = m_close_asked.find(info.id);
        if (closes != m_close_asked.end()){
            if (info.running && QDateTime::currentMSecsSinceEpoch() < closes->second){
                info.closing = true;
            }else{
                m_close_asked.erase(closes);
            }
        }
    }
    //  A console without a name of its own is called what it is.
    std::map<QString, int> called;
    for (InstanceInfo& info : fresh){
        const QString console = play_text(info, "console");
        if (info.name.isEmpty() && !console.isEmpty()){
            const QString name = console_display_name(console);
            const int number = ++called[name];
            info.name = number == 1 ? name : name + " #" + QString::number(number);
        }
    }
    std::vector<QPixmap> pictures(fresh.size());
    for (size_t c = 0; c < fresh.size(); c++){
        if (!fresh[c].picture.isNull()){
            pictures[c] = QPixmap::fromImage(fresh[c].picture);
            fresh[c].picture = QImage();
        }
    }
    m_consoles = std::move(fresh);
    m_console_pictures = std::move(pictures);
}
const QPixmap& Canvas::installation_picture(size_t index) const{
    static const QPixmap NONE;
    return index < m_console_pictures.size() ? m_console_pictures[index] : NONE;
}
const InstanceInfo* Canvas::live_elsewhere() const{
    if (m_app.stream_state){
        const StreamButtonState own = m_app.stream_state();
        if (own.live_since > 0 || own.look == StreamButtonState::Look::LIVE || own.look == StreamButtonState::Look::BUSY){
            return nullptr;
        }
    }
    for (const InstanceInfo& info : m_consoles){
        if (info.id != own_id() && info.running && play_number(info, "live_since", 0) > 0){
            return &info;
        }
    }
    return nullptr;
}
QString Canvas::own_id() const{
    return m_request.overview ? QString() : m_test_mode ? QString("1") : QString::fromStdString(current_instance());
}

//  ---- what plays here

PlayNow Canvas::play_now() const{
    if (m_page != nullptr){
        const PlayNow now = m_page->playing();
        if (now.on || !now.error.isEmpty()){
            return now;
        }
    }
    return m_parked != nullptr ? m_parked->playing() : PlayNow();
}
QJsonObject Canvas::play_report(const PlayNow& now) const{
    QJsonObject out;
    const QString console = console_code();
    if (!console.isEmpty()){
        out["console"] = console;
    }
    if (!m_known_board.isEmpty()){
        out["board"] = m_known_board;
    }
    if (!m_known_card.isEmpty()){
        out["card"] = m_known_card;
    }
    const qint64 live = m_app.stream_state ? m_app.stream_state().live_since : 0;
    if (live > 0){
        out["live_since"] = (double)live;
    }
    if (!resume_game().isEmpty()){
        out["resume_game"] = m_resume_game;
        out["resume_program"] = m_resume_program;
    }
    if (now.on){
        out["since"] = (double)now.since;
        out["fps"] = std::round(now.fps);
        if (now.stopping){
            out["stopping"] = true;
        }
        out["left"] = TimeLeft::to_json(TimeLeft::now());
        const StoryProgress story = story_progress();
        if (story.running){
            out["part"] = (double)story.part_number;
            out["parts"] = (double)story.part_count;
            out["part_name"] = QString::fromStdString(story.part);
            out["badges"] = (double)badges_had_count(story);
            out["badges_total"] = (double)story.badges.size();
        }
        if (!now.doing.isEmpty()){
            out["doing"] = now.doing;
        }
    }else if (!now.error.isEmpty()){
        out["error"] = now.error;
        out["since"] = (double)now.since;
    }
    return out;
}
QImage Canvas::player_picture() const{
    return play_now().picture;
}
bool Canvas::player_can_stop() const{
    return m_test_mode || play_now().can_stop;
}
void Canvas::stop_player(){
    for (Page* page : {m_page.get(), m_parked.get()}){
        if (page != nullptr && page->playing().on){
            page->stop_playing(*this);
            redraw();
            return;
        }
    }
    //  A program on a page of its own.
    if (m_app_busy && m_app.stop_program){
        m_app.stop_program();
    }
}

//  ---- from room to room

std::unique_ptr<Page> Canvas::take_parked(){
    std::unique_ptr<Page> page = std::move(m_parked);
    if (page != nullptr){
        page->park(*this, false);
    }
    return page;
}
//  The page of a game. While another one plays here that one comes instead:
//  two programs cannot have the same board and the same picture.
std::unique_ptr<Page> Canvas::make_game(int game, const QString& program, bool run){
    if (m_parked != nullptr){
        if (m_parked->plays()){
            return take_parked();
        }
        m_parked.reset();
    }
    if (game < 0 || game >= (int)m_request.games.size()){
        return std::unique_ptr<Page>(new GamesRoom(*this, game));
    }
    return std::unique_ptr<Page>(new GameRoom(*this, game, program, run));
}
//  The page that plays is put aside, and goes on; another one goes.
void Canvas::put_aside(){
    if (m_page == nullptr){
        return;
    }
    if (m_new){
        m_page->park(*this, true);
        if (m_page->stays()){
            m_parked = std::move(m_page);
            return;
        }
    }
    m_page.reset();
}
void Canvas::step_parked(double dt){
    //  (Not only in the room of the stream: the picture is that of the moment.)
    if (m_new && !m_test_mode){
        StreamMoments::instance().look(dt, [this]{ return stream_picture(*this); });
    }
    if (m_parked == nullptr){
        return;
    }
    m_parked->step(dt);
    if (!m_parked->stays() && m_parked->may_leave(*this)){
        m_parked.reset();
    }
}

void Canvas::go_stage(){
    if (m_page != nullptr && (m_page->plays() || m_page->stays())){
        return;
    }
    if (m_parked == nullptr){
        go_games();
        return;
    }
    queue_page([this]() -> std::unique_ptr<Page>{
        std::unique_ptr<Page> page = take_parked();
        return page != nullptr ? std::move(page) : std::unique_ptr<Page>(new GamesRoom(*this, -1));
    });
}
int Canvas::game_index(const QString& name) const{
    for (size_t c = 0; c < m_request.games.size(); c++){
        if (m_request.games[c].name == name){
            return (int)c;
        }
    }
    return -1;
}
bool Canvas::resume_fits() const{
    const QString console = console_code();
    if (console.isEmpty() || m_resume_game.isEmpty()){
        return true;
    }
    const int game = game_index(m_resume_game);
    if (game < 0){
        //  The list of the games is not read yet.
        const QStringList consoles = consoles_of_game(m_resume_game);
        return consoles.isEmpty() || consoles.contains(console);
    }
    const HomeGame& info = m_request.games[(size_t)game];
    for (const HomeProgram& program : m_request.programs){
        if (program.game == game && program.name == m_resume_program){
            return program_is_for_console(program, info, console);
        }
    }
    return game_is_for_console(info, console);
}
void Canvas::go_on(){
    fill_games();
    const int game = game_index(resume_game());
    if (game >= 0 && !m_resume_program.isEmpty()){
        run_program(game, m_resume_program);
    }else{
        go_games();
    }
}
void Canvas::go_resume_page(){
    fill_games();
    const int game = game_index(resume_game());
    if (game >= 0 && !m_resume_program.isEmpty()){
        pick_program(game, m_resume_program);
    }else{
        go_games();
    }
}
//  The window around the consoles and the screens of the setup have no games:
//  the main window of a console lists them. A room that needs them was an
//  empty list there ("There are no games for this console yet", 1 January
//  2027: a new 3DS, with Games pressed next to the first step of its setup).
bool Canvas::lacks_games() const{
    return !m_app_mode && (m_request.overview || (m_request.games.empty() && !m_request.list_games));
}
void Canvas::go_main_window(const QString& room){
    if (m_request.overview){
        QString where;
        for (const InstanceInfo& info : m_consoles){
            if (info.running && !info.closing && (where.isEmpty() || info.main)){
                where = info.id;
            }
        }
        open_console(where.isEmpty() ? QString("1") : where, room);
        return;
    }
    //  The setup is over, with what was chosen so far; the main window comes
    //  with that room.
    if (m_finished || (m_page != nullptr && !m_page->may_leave(*this))){
        return;
    }
    m_result.open_panel = "room " + room;
    finish();
}
void Canvas::go_room(const QString& name){
    if (name == "say"){
        open_say();
        return;
    }
    if (name != "now" && name != "devices" && name != "runs" && lacks_games()){
        go_main_window(name);
        return;
    }
    if (name == "stage"){
        go_stage();
        return;
    }
    if (name == "setup"){
        go_console_again(-1);
        return;
    }
    if (name == "go-on"){
        go_on();
        return;
    }
    const QString page = name == "settings" ? QString("preferences") : name;
    if (m_page != nullptr && !m_pending && page_name() == page){
        return;
    }
    if (m_page != nullptr && !m_page->may_leave(*this)){
        return;
    }
    if (name == "games"){
        go_games();
        return;
    }
    if (name == "trade" || name.startsWith("trade:")){
        //  ("trade:PokemonSV": with the list of that game.)
        const QString list = name.section(':', 1);
        fill_games();
        int game = -1;
        for (const HomeProgram& program : m_request.programs){
            if (program.name == TRADE_PROGRAM){
                game = program.game;
            }
        }
        if (game < 0){
            return;
        }
        queue_page([this, game, list]() -> std::unique_ptr<Page>{
            if (m_parked != nullptr && m_parked->plays()){
                //  (The trading itself comes back; another program goes on behind it.)
                if (m_parked->playing().program == TRADE_PROGRAM){
                    return take_parked();
                }
            }
            std::unique_ptr<TradeRoom> room(new TradeRoom(*this, game));
            room->show_list(list);
            return room;
        });
        return;
    }
    if (name.startsWith("collection")){
        fill_games();
    }
    queue_page([this, name]() -> std::unique_ptr<Page>{
        if (name == "devices"){
            return std::unique_ptr<Page>(new DevicesRoom(*this));
        }
        if (name == "runs"){
            return std::unique_ptr<Page>(new RunsRoom(*this));
        }
        if (name == "settings"){
            return std::unique_ptr<Page>(new SettingsRoom(*this));
        }
        if (name == "together"){
            return std::unique_ptr<Page>(new TogetherRoom(*this));
        }
        if (name.startsWith("collection")){
            //  "collection:PokemonFRLG": with that game open.
            return std::unique_ptr<Page>(new CollectionRoom(*this, name.mid(11)));
        }
        return std::unique_ptr<Page>(new NowRoom(*this));
    });
}

//  ---- the other installations

void Canvas::open_console(const QString& id, const QString& room){
    if (id.isEmpty() || id == own_id()){
        go_room(room);
        return;
    }
    if (m_test_mode){
        m_last_url = "console:" + id + "/" + room;
        return;
    }
    if (m_request.instance_open){
        m_request.instance_open(id);
    }else{
        send_instance_command(instance_link_name(shared_base_path(), "hub"), "open " + id);
    }
    if (room.isEmpty()){
        return;
    }
    //  It may still have to start: asked again until it answers.
    m_room_for = id;
    m_room_wanted = room;
    m_room_tries = 60;
    if (!m_room_timer.isActive()){
        m_room_timer.setInterval(500);
        m_room_timer.disconnect(this);
        connect(&m_room_timer, &QTimer::timeout, this, [this]{
            const bool taken = send_instance_command(
                instance_link_name(shared_base_path(), "i" + m_room_for), "room " + m_room_wanted, 100
            );
            if (taken || --m_room_tries <= 0){
                m_room_timer.stop();
            }
        });
        m_room_timer.start();
    }
}
QString Canvas::create_installation(){
    if (m_test_mode){
        return "6";
    }
    const QString made = InstanceRegistry(shared_base_path()).create(QDateTime::currentMSecsSinceEpoch());
    if (!made.isEmpty()){
        open_console(made, QString());
    }
    m_consoles_wait = 100;
    return made;
}
void Canvas::stop_console(const QString& id){
    for (const InstanceInfo& info : m_consoles){
        if (info.id != id || !plays_now(info) || console_stops(info)){
            continue;
        }
        m_stop_asked[id] = {play_number(info, "since", 0), QDateTime::currentMSecsSinceEpoch() + 5000};
        if (m_test_mode){
            m_last_url = "stop:" + id;
        }
        if (id == own_id()){
            stop_player();
        }else if (!m_test_mode && !stop_instance_program(id)){
            m_stop_asked.erase(id);
            global_logger_tagged().log("Installations: installation " + id.toStdString() + " did not answer a request to stop its program.", COLOR_RED);
        }
        m_consoles_wait = 100;
        redraw();
        return;
    }
}
bool Canvas::console_stops(const InstanceInfo& info) const{
    if (!plays_now(info)){
        return false;
    }
    if (info.play.value("stopping").toBool()){
        return true;
    }
    const auto it = m_stop_asked.find(info.id);
    return it != m_stop_asked.end() && it->second.first == play_number(info, "since", 0) && QDateTime::currentMSecsSinceEpoch() < it->second.second;
}
//  In one press: nothing is lost. What is on the screen is up to a second old,
//  so it is looked at once more.
void Canvas::close_quiet_console(const QString& id){
    if (!m_test_mode){
        const bool plays = id == own_id() ? play_now().on || m_app_busy
            : InstanceRegistry(shared_base_path()).read(id, QDateTime::currentMSecsSinceEpoch(), false).state == "running";
        if (plays){
            m_consoles_wait = 100;
            return;
        }
    }
    close_installation(id);
}
void Canvas::close_installation(const QString& id){
    if (m_test_mode){
        m_last_url = "close:" + id;
        return;
    }
    //  (As long as the window around the consoles waits for it.)
    m_close_asked[id] = QDateTime::currentMSecsSinceEpoch() + 20000;
    if (id == own_id()){
        //  (Not over the link: this window would wait for its own answer.)
        close_instance_windows();
    }else if (m_request.instance_close){
        m_request.instance_close(id);
    }else{
        send_instance_command(instance_link_name(shared_base_path(), "i" + id), "close");
    }
    m_consoles_wait = 100;
}
bool Canvas::remove_installation(const QString& id){
    m_consoles_wait = 100;
    if (m_test_mode){
        return true;
    }
    return m_request.instance_remove ? m_request.instance_remove(id)
        : InstanceRegistry(shared_base_path()).remove(id, QDateTime::currentMSecsSinceEpoch());
}
void Canvas::rename_installation(const QString& id, const QString& name){
    m_consoles_wait = 100;
    if (m_test_mode){
        return;
    }
    if (m_request.instance_rename){
        m_request.instance_rename(id, name);
    }else{
        InstanceRegistry(shared_base_path()).rename(id, name);
    }
}
void Canvas::set_installation_at_start(const QString& id, bool on){
    m_consoles_wait = 100;
    if (m_test_mode){
        return;
    }
    if (m_request.instance_set_at_start){
        m_request.instance_set_at_start(id, on);
    }else{
        InstanceRegistry(shared_base_path()).set_at_start(id, on);
    }
}

//  ---- the bar

void Canvas::paint_side(QPainter& painter){
    Kit kit(*this, painter, 0);
    const Skin& s = kit.s;
    const QString at = m_page == nullptr ? QString() : QString::fromLatin1(m_page->arm());
    //  The cross: the logo is the menu.
    const double cx = 134;
    const double cy = 104;
    struct Arm{
        const char* id;
        const char* room;
        QString words;
        QRectF r;
    };
    const Arm arms[4]{
        {"arm:games", "games", T("Games"), QRectF(92, 22, 84, 56)},
        {"arm:devices", "devices", T("Devices"), QRectF(14, 78, 92, 52)},
        {"arm:together", "together", T("Together"), QRectF(162, 78, 92, 52)},
        {"arm:runs", "runs", T("Runs"), QRectF(92, 130, 84, 56)},
    };
    QPainterPath cross;
    cross.addRoundedRect(QRectF(92, 22, 84, 164), 16, 16);
    QPainterPath wide;
    wide.addRoundedRect(QRectF(14, 78, 240, 52), 16, 16);
    painter.setPen(Qt::NoPen);
    painter.setBrush(s.ctl);
    painter.drawPath(cross.united(wide));
    for (const Arm& arm : arms){
        const bool on = at == QString::fromLatin1(arm.room);
        const bool over = kit.hit(arm.id, arm.r);
        if (on || over){
            kit.box(arm.r.adjusted(2, 2, -2, -2), 14, on ? NEW_BLUE : with_alpha(s.mut, 0.22));
        }
        kit.focus(arm.id, arm.r.adjusted(2, 2, -2, -2), 14);
        const double ty = arm.r.top() < 40 ? 44 : arm.r.top() > 100 ? 164 : arm.r.center().y();
        const double tx = arm.r.left() < 40 ? 59 : arm.r.left() > 150 ? 209 : arm.r.center().x();
        const double px = Kit::fitted(arm.words, 14.5, 600, 72);
        kit.text(arm.words, tx, ty, px, 600, on ? NEW_ON_BLUE : s.tx, Qt::AlignHCenter, 78);
    }
    const bool now = at == "now";
    const bool over = kit.hit("arm:now", QRectF(cx - 26, cy - 26, 52, 52));
    painter.setPen(QPen(s.side, 5));
    painter.setBrush(now ? NEW_BLUE : over ? s.mut : s.tx);
    painter.drawEllipse(QPointF(cx, cy), 27, 27);
    kit.icon("play", cx + 1, cy, 26, now ? NEW_ON_BLUE : s.side, 2, true);
    kit.focus("arm:now", QRectF(cx - 26, cy - 26, 52, 52), 26);

    //  Say what you want.
    const QRectF say(18, 208, 232, 44);
    const bool say_over = kit.hit("arm:say", say);
    kit.box(say, 13, s.ctl, say_over ? s.mut : QColor(), 1.6);
    kit.icon("search", say.left() + 22, say.center().y(), 18, s.mut, 2.2);
    const QString ask = T("Say what you want");
    kit.text(ask, say.left() + 40, say.center().y(), Kit::fitted(ask, 15.5, 500, 136), 500, s.mut, Qt::AlignLeft, 138);
    kit.text("Ctrl K", say.right() - 12, say.center().y(), 12.5, 600, s.dim, Qt::AlignRight);
    kit.focus("arm:say", say, 13);

    //  What plays now.
    std::vector<size_t> shown;
    for (int round = 0; round < 2; round++){
        for (size_t c = 0; c < m_consoles.size(); c++){
            if (plays_now(m_consoles[c]) == (round == 0) && m_consoles[c].running){
                shown.push_back(c);
            }
        }
    }
    kit.text(T("Playing now"), 20, 282, 14.5, 600, s.mut, Qt::AlignLeft, 200);
    if (shown.empty()){
        kit.para(T("Nothing plays. Pick a game with the arm at the top."), 20, 302, 226, 15, s.dim, 21, 3);
    }
    const bool on_stage = m_page != nullptr && m_page->plays();
    for (size_t k = 0; k < shown.size() && k < 5; k++){
        const InstanceInfo& info = m_consoles[shown[k]];
        const QRectF r(12, 304 + (double)k * 82, 244, 78);
        const QString id = "arm:con:" + info.id;
        const bool here = info.id == own_id() && on_stage;
        //  Stop, or Close when nothing plays: without opening it first (2
        //  January 2027, MajorLOL: "an extra stop option, it takes too long").
        const bool plays = plays_now(info);
        const QString error = play_text(info, "error");
        const bool stops = console_stops(info);
        const bool closes = !plays && !info.closing && error.isEmpty() && (info.state == "games" || info.state == "program") && (info.id != own_id() || m_app_mode);
        const QString quick = (plays ? "arm:stop:" : "arm:close:") + info.id;
        const QRectF quick_r(r.right() - 42, r.top() + 36, 32, 32);
        const bool row_hot = kit.hit(id, r);
        const bool quick_hot = (plays || closes) && kit.hit(quick, quick_r, !stops);
        const bool hot = row_hot || quick_hot;
        if (here || hot){
            kit.box(r, 14, here ? s.ctl : with_alpha(s.ctl, 0.5));
        }
        const QRectF pic(r.left() + 9, r.top() + 11, 90, 56);
        const QPixmap& image = installation_picture(shown[k]);
        const PlayTitle title = play_title(info.title);
        if (plays && !image.isNull()){
            kit.picture(image, pic, 8);
        }else if (plays && !title.game.isEmpty()){
            kit.picture(game_picture(title.game), pic, 8);
        }else{
            kit.box(pic, 8, s.ctl);
            machine(kit, play_text(info, "console"), pic.center().x(), pic.center().y(), 40, s.mut);
        }
        painter.setPen(QPen(s.side, 2));
        painter.setBrush(light_of(info));
        painter.drawEllipse(QPointF(pic.right() - 3, pic.bottom() - 3), 6, 6);
        kit.text(instance_name_text(info), r.left() + 110, r.top() + 27, 16, 600, s.tx, Qt::AlignLeft, 126);
        const bool phone = phone_waits_for_person(error);
        const QString more = stops ? T("Stops...") : quick_hot ? (plays ? T("Stop") : T("Close")) : phone ? T("Look at your phone") : !error.isEmpty() ? T("Stopped with an error") : plays ? (title.program.isEmpty() ? info.title : title.program) : instance_state_text(info);
        kit.text(more, r.left() + 110, r.top() + 50, 13.5, 500, phone ? NEW_WARN : !error.isEmpty() ? NEW_BAD : quick_hot ? s.tx : !stops && title.program.contains("AI Plays") ? NEW_AI : s.mut, Qt::AlignLeft, plays || closes ? 84 : 126);
        if (plays || closes){
            const double opacity = painter.opacity();
            painter.setOpacity(stops ? 0.45 * opacity : opacity);
            kit.box(quick_r, 10, quick_hot ? (plays ? NEW_LIVE : s.line) : with_alpha(s.mut, 0.18));
            kit.icon(plays ? "stop" : "close", quick_r.center().x(), quick_r.center().y(), 18, !plays ? s.tx : quick_hot ? QColor(Qt::white) : NEW_LIVE, 2.2);
            painter.setOpacity(opacity);
            kit.focus(quick, quick_r, 10);
        }
        kit.focus(id, r, 14);
    }

    //  At the bottom: the stream, the settings, and which build this is.
    auto low = [&](const QString& id, const QRectF& r, const QString& icon, const QString& words, bool on, const QColor& color, bool enabled){
        const bool hot = kit.hit(id, r, enabled);
        if (on || hot){
            kit.box(r, 13, on ? s.ctl : with_alpha(s.ctl, 0.6));
        }
        kit.icon(icon, r.left() + 24, r.center().y(), 20, color, 2);
        kit.text(words, r.left() + 46, r.center().y(), 16, 600, enabled ? s.tx : s.dim, Qt::AlignLeft, r.width() - 56);
        kit.focus(id, r, 13);
    };
    //  One stream, of one of the consoles: each of them shows it, and goes to it.
    const InstanceInfo* elsewhere = live_elsewhere();
    if ((m_app.stream_state && m_app.stream_pressed) || elsewhere != nullptr || m_test_mode){
        StreamButtonState state = m_app.stream_state ? m_app.stream_state() : StreamButtonState();
        if (elsewhere != nullptr){
            state.look = StreamButtonState::Look::LIVE;
            state.text = T("Live %1").arg(short_time(QDateTime::currentMSecsSinceEpoch() - (qint64)play_number(*elsewhere, "live_since", 0)));
        }
        const bool live = state.look == StreamButtonState::Look::LIVE;
        low("app:stream", QRectF(12, 730, 244, 46), "live", state.text.isEmpty() ? T("Start stream") : state.text, live,
            live ? NEW_LIVE : state.look == StreamButtonState::Look::PROBLEM ? NEW_WARN : s.mut, m_app_mode || elsewhere != nullptr || m_test_mode);
    }
    const QString newer = m_app.update_build ? m_app.update_build() : QString();
    low("arm:settings", QRectF(12, 782, 244, 46), "gear", T("Settings"), at == "settings", newer.isEmpty() ? s.mut : NEW_BLUE, true);
    if (newer.isEmpty()){
        kit.text(QString::fromStdString(PROGRAM_NAME + " " + PROGRAM_BUILD), 20, 852, 13, 500, s.dim, Qt::AlignLeft, 230);
    }else{
        low("app:update", QRectF(12, 832, 244, 42), "down", T("Update %1").arg(newer), false, NEW_BLUE, true);
    }
}

bool Canvas::side_activate(const QString& id){
    if (!id.startsWith("arm:")){
        return false;
    }
    const QString what = id.mid(4);
    if (what == "say"){
        open_say();
    }else if (what.startsWith("stop:")){
        stop_console(what.mid(5));
    }else if (what.startsWith("close:")){
        close_quiet_console(what.mid(6));
    }else if (what.startsWith("con:")){
        const QString which = what.mid(4);
        bool plays = false;
        for (const InstanceInfo& info : m_consoles){
            plays |= info.id == which && (plays_now(info) || !play_text(info, "error").isEmpty());
        }
        open_console(which, plays ? "stage" : "games");
    }else if (what == "together" && m_page != nullptr && QString::fromLatin1(m_page->arm()) == "together"){
        //  (Here already: a program for trading that runs stays on the screen.)
    }else{
        go_room(what);
    }
    return true;
}

//  ---- say what you want

void Canvas::open_say(){
    fill_games();
    m_say_open = true;
    m_say_text.clear();
    m_say_pick = 0;
    m_say_since = m_now;
    fill_say();
    redraw();
}
void Canvas::close_say(){
    m_say_open = false;
    redraw();
}
void Canvas::fill_say(){
    m_say_rows.clear();
    //  (Pokemon is found with and without its accent.)
    auto plain = [](const QString& text){
        return text.toLower().replace(QChar(0xe9), QChar('e'));
    };
    const QStringList words = plain(m_say_text.simplified()).split(' ', Qt::SkipEmptyParts);
    auto fits = [&](const QString& text){
        const QString low = plain(text);
        for (const QString& word : words){
            if (!low.contains(word)){
                return false;
            }
        }
        return true;
    };
    struct Known{
        const char* icon;
        QString words;
        const char* also;   //  other words for it (in English and in the language of the program)
        const char* act;
    };
    std::vector<Known> known{
        {"play", T("What plays now"), "now playing", "arm:now"},
        {"pad", T("Pick a game"), "games start", "arm:games"},
        {"chat", T("The stream and its viewers"), "twitch chat stream vote blob", "arm:together"},
        {"swap", T("Link trade between two Switches"), "trade evolve swap pokemon", "arm:trade"},
        {"ball", T("Collection"), "collection pokedex missing catch pokemon", "arm:collection"},
        {"m-board", T("Devices"), "board capture card console com", "arm:devices"},
        {"plus", T("New console"), "add console setup", "arm:devices"},
        {"shot", T("Runs"), "history errors health", "arm:runs"},
        {"gear", T("Settings"), "language day night theme update", "arm:settings"},
    };
    if (play_now().can_stop || m_test_mode){
        known.insert(known.begin(), {"stop", T("Stop what plays here"), "stop", "say:stop"});
    }
    if (m_app.buttons){
        known.push_back({"pad", T("The buttons of the controller"), "keys keyboard map", "app:buttons"});
    }
    if (m_app.output){
        known.push_back({"more", T("The whole log"), "log output", "app:log"});
    }
    if (m_app.claude || m_test_mode){
        known.push_back({"star", T("AI Assistant"), "assistant ai claude gpt key", "app:claude"});
    }
    auto known_fits = [&](const Known& one){
        return fits(one.words + " " + one.also + " " + T(one.also));
    };
    const size_t MOST = 8;
    //  What is asked in one word of the window itself comes before the programs.
    if (words.size() == 1 && words[0].size() >= 3){
        for (const Known& one : known){
            const QStringList also = plain(QString(one.also) + " " + T(one.also)).split(' ', Qt::SkipEmptyParts);
            if (m_say_rows.size() < 2 && also.contains(words[0])){
                m_say_rows.push_back({one.icon, one.words, QString(), one.act, false});
            }
        }
    }
    const size_t first = m_say_rows.size();
    if (!words.isEmpty()){
        //  Programs first: that is what is asked most.
        //  Those with the words in their name come before those that only tell
        //  about it, and the game that was played last before the others.
        std::vector<std::pair<int, size_t>> found;
        for (size_t c = 0; c < m_request.programs.size(); c++){
            const HomeProgram& program = m_request.programs[c];
            if (program.game < 0 || program.game >= (int)m_request.games.size()){
                continue;
            }
            const QString game = m_request.games[(size_t)program.game].name;
            const QString name = game + " " + program.name + " " + T(program.name.toUtf8().constData());
            const bool named = fits(name);
            if (named || fits(name + " " + program.description)){
                found.emplace_back((named ? 0 : 2) + (game == m_resume_game ? 0 : 1), c);
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b){ return a.first < b.first; });
        for (size_t k = 0; k < found.size() && k < 4; k++){
            const HomeProgram& program = m_request.programs[found[k].second];
            m_say_rows.push_back({
                is_ai_program(program) ? "star" : "play", program.name, short_game_name(m_request.games[(size_t)program.game].name),
                "say:prog:" + QString::number(found[k].second), is_ai_program(program)
            });
        }
        for (size_t c = 0; c < m_request.games.size() && m_say_rows.size() < first + 5; c++){
            if (fits(m_request.games[c].name)){
                m_say_rows.push_back({"pad", m_request.games[c].name, T("Game"), "say:game:" + QString::number(c), false});
            }
        }
    }
    for (const InstanceInfo& info : m_consoles){
        if (m_say_rows.size() < MOST && !words.isEmpty() && fits(instance_name_text(info))){
            m_say_rows.push_back({"m-handheld", instance_name_text(info), instance_state_text(info), "arm:con:" + info.id, false});
        }
    }
    for (const Known& one : known){
        bool there = false;
        for (size_t c = 0; c < first; c++){
            there = there || m_say_rows[c].act == one.act;
        }
        if (!there && m_say_rows.size() < MOST && known_fits(one)){
            m_say_rows.push_back({one.icon, one.words, QString(), one.act, false});
        }
    }
    if (!words.isEmpty() && (m_app.claude || m_test_mode)){
        m_say_rows.push_back({"star", T("Let an AI do it: %1").arg(m_say_text.simplified()), T("AI Assistant"), "say:ai", true});
    }
    m_say_pick = std::clamp(m_say_pick, 0, std::max(0, (int)m_say_rows.size() - 1));
}
void Canvas::say_activate(const QString& id){
    if (id == "say:close" || id == "say:box"){
        if (id == "say:close"){
            close_say();
        }
        return;
    }
    if (id.startsWith("say:row:")){
        const size_t row = (size_t)id.mid(8).toInt();
        if (row >= m_say_rows.size()){
            return;
        }
        const QString act = m_say_rows[row].act;
        const QString said = m_say_text.simplified();
        close_say();
        if (act == "say:stop"){
            stop_player();
        }else if (act.startsWith("say:game:")){
            const int game = act.mid(9).toInt();
            if (m_request.overview){
                open_console(QString(), QString());
            }else if (m_page == nullptr || m_page->may_leave(*this)){
                go_programs(game);
            }
        }else if (act.startsWith("say:prog:")){
            const size_t index = (size_t)act.mid(9).toInt();
            if (index < m_request.programs.size() && (m_page == nullptr || m_page->may_leave(*this))){
                const HomeProgram program = m_request.programs[index];
                if (program.name == TRADE_PROGRAM){
                    go_room("trade");
                }else{
                    pick_program(program.game, program.name);
                }
            }
        }else if (act == "say:ai"){
            if (m_app.ask_assistant){
                m_app.ask_assistant(said);
            }else if (m_app.claude){
                copy_text(said);
                m_app.claude(true);
            }
        }else if (act.startsWith("app:")){
            app_activate(act);
        }else{
            side_activate(act);
        }
    }
}
bool Canvas::say_key(QKeyEvent& event){
    if (!m_say_open){
        if (event.key() == Qt::Key_K && (event.modifiers() & Qt::ControlModifier) && m_page != nullptr && m_page->is_room()){
            open_say();
            return true;
        }
        return false;
    }
    switch (event.key()){
    case Qt::Key_Escape:
        close_say();
        return true;
    case Qt::Key_Down:
    case Qt::Key_Tab:
        m_say_pick = m_say_rows.empty() ? 0 : (m_say_pick + 1) % (int)m_say_rows.size();
        break;
    case Qt::Key_Up:
    case Qt::Key_Backtab:
        m_say_pick = m_say_rows.empty() ? 0 : (m_say_pick + (int)m_say_rows.size() - 1) % (int)m_say_rows.size();
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!m_say_rows.empty()){
            say_activate("say:row:" + QString::number(m_say_pick));
        }
        return true;
    case Qt::Key_Backspace:
        if (event.modifiers() & Qt::ControlModifier){
            m_say_text.clear();
        }else{
            m_say_text.chop(1);
        }
        m_say_pick = 0;
        fill_say();
        break;
    default:{
        QString typed = event.text();
        if (event.key() == Qt::Key_V && (event.modifiers() & Qt::ControlModifier)){
            typed = QGuiApplication::clipboard()->text().simplified().left(120);
        }
        if (!typed.isEmpty() && typed[0].isPrint() && m_say_text.size() < 160){
            m_say_text += typed;
            m_say_pick = 0;
            fill_say();
        }
        break;
    }
    }
    update();
    return true;
}
void Canvas::paint_say(QPainter& painter){
    Kit kit(*this, painter, 0);
    const Skin& s = kit.s;
    const double a = m_test_mode ? 1.0 : eo(clamp01((m_now - m_say_since) / 0.14));
    const QRectF all = screen_rect();
    painter.setOpacity(a);
    painter.fillRect(QRectF(all.left() / KIT, all.top() / KIT, all.width() / KIT, all.height() / KIT), QColor(0, 0, 0, s.dark ? 150 : 90));
    add_hit("say:close", all, true, false);
    const double h = 74 + (double)m_say_rows.size() * 58 + (m_say_rows.empty() ? 60 : 12);
    const QRectF r(420, 140, 760, h);
    add_hit("say:box", Kit::on_canvas(r, 0), true, false);
    kit.box(r, 22, s.panel, s.line, 1.6);
    kit.icon("search", r.left() + 36, r.top() + 37, 24, NEW_BLUE, 2.4);
    if (m_say_text.isEmpty()){
        kit.text(T("Say what you want: \"shiny Pikachu\", \"trade\", \"stop\"..."), r.left() + 68, r.top() + 37, 20, 500, s.dim, Qt::AlignLeft, 620);
        kit.line(r.left() + 65, r.top() + 25, r.left() + 65, r.top() + 49, NEW_BLUE, 2);
    }else{
        const double w = kit.text(m_say_text, r.left() + 68, r.top() + 37, 21, 600, s.tx, Qt::AlignLeft, 640);
        kit.line(r.left() + 71 + w, r.top() + 25, r.left() + 71 + w, r.top() + 49, NEW_BLUE, 2);
    }
    kit.line(r.left() + 16, r.top() + 72, r.right() - 16, r.top() + 72, s.line);
    double y = r.top() + 78;
    for (size_t c = 0; c < m_say_rows.size(); c++){
        const SayRow& row = m_say_rows[c];
        const QRectF at(r.left() + 10, y, r.width() - 20, 54);
        const QString id = "say:row:" + QString::number(c);
        const bool over = kit.hit(id, at, true, false);
        const bool on = (int)c == m_say_pick;
        if (on || over){
            kit.box(at, 14, on ? s.ctl : with_alpha(s.ctl, 0.45));
        }
        const QColor color = row.ai ? NEW_AI : s.mut;
        kit.icon(row.icon, at.left() + 28, at.center().y(), row.icon.startsWith("m-") ? 30 : 20, color, 2.2, row.icon == "play");
        const double mw = row.more.isEmpty() ? 0 : text_width(ui_font(15, 500), row.more);
        kit.text(row.words, at.left() + 56, at.center().y(), 18, 600, row.ai ? NEW_AI : s.tx, Qt::AlignLeft, at.width() - 100 - std::min(mw, 260.0));
        if (mw > 0){
            kit.text(row.more, at.right() - 18, at.center().y(), 15, 500, s.mut, Qt::AlignRight, 260);
        }
        y += 58;
    }
    if (m_say_rows.empty()){
        kit.text(T("Nothing with that name."), r.center().x(), y + 24, 17, 500, s.mut, Qt::AlignHCenter);
    }
    painter.setOpacity(1.0);
}

//  Behind the rooms: one colour, and that of the bar next to it.
void Canvas::paint_flat(QPainter& painter){
    const bool room = m_page != nullptr && m_page->is_room();
    painter.fillRect(rect(), room ? skin().bg : skin_of(true).bg);
    if (room && !m_page->covers_all()){
        painter.fillRect(QRectF(0, 0, m_offset.x() + SIDE_W * KIT * m_scale, height()), skin().side);
    }
}



//  ---------------------------------------------------------------------
//  A program with a page of its own, and the settings: next to the bar
//  ---------------------------------------------------------------------

void HostPage::paint_new(Canvas& canvas, QPainter& painter){
    Kit kit(canvas, painter);
    const Skin& s = kit.s;
    const bool busy = canvas.app_busy();
    kit.button("host-back", QString(), QRectF(24, 22, 44, 44), Press::PLAIN, "back");
    double x = 86;
    if (!m_game_name.isEmpty()){
        x += kit.text(short_game_name(m_game_name), x, 45, 17, 500, s.mut, Qt::AlignLeft, 340) + 14;
        kit.icon("forward", x + 4, 45, 14, s.dim, 2.2);
        x += 24;
    }
    //  On the right: does it run, and is the controller there.
    double right = 1306;
    if (is_program()){
        QString words = canvas.app_state_text().isEmpty() ? (busy ? T("Running") : T("Ready")) : canvas.app_state_text();
        QColor color = busy ? NEW_OK : s.dim;
        if (!busy && !canvas.app_error().isEmpty()){
            const bool phone = phone_waits_for_person(canvas.app_error());
            words = phone ? T("Look at your phone") : T("Stopped with an error: %1").arg(error_in_words(canvas.app_error()));
            color = phone ? NEW_WARN : NEW_BAD;
        }
        words = QFontMetricsF(ui_font(16, 500)).elidedText(words, Qt::ElideRight, 420);
        const double w = text_width(ui_font(16, 500), words) + 18;
        kit.lamp(right - w, 45, color, words, 16);
        right -= w + 26;
        if (!canvas.app_controllers().empty()){
            ChipKind kind = ChipKind::DIM;
            const QString summary = controller_summary(canvas.app_controllers(), kind);
            const double cw = text_width(ui_font(16, 500), summary) + 18;
            kit.lamp(right - cw, 45, kind == ChipKind::GREEN_RING ? NEW_OK : kind == ChipKind::DIM ? s.dim : NEW_WARN, summary, 16);
            right -= cw + 26;
        }
    }
    kit.head(T(m_title.toUtf8().constData()), x, 45, 36, s.tx, std::max(160.0, right - x));
    kit.box(QRectF(16, 78, 1300, 808), 18, s.panel, s.line);
}


#endif

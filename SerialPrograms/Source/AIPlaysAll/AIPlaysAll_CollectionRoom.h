/*  AIPlaysAll Collection Room
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The room "Collection" of the new look: which Pokemon the player has and
 *  misses, in all games together or in one of them, and what to do for those
 *  that are missing. Its big button opens the program that gets the most of
 *  them, with its options filled in; the player still presses Start there,
 *  since most programs ask for a place to stand.
 *
 *    left    the games, those with Pokemon first;
 *    middle  the Pokedex of the chosen one, as pictures;
 *    right   what to do for what is missing, or all about one Pokemon.
 *
 *  What the player has is in AIPlaysAll_Collection.h, which Pokemon a game has
 *  in AIPlaysAll_CollectionData.h, and the programs that catch them are in
 *  AIPlaysAll_CollectionWays.h.
 *
 *  Only AIPlaysAll_NewRooms.h includes this file, in the unnamed namespace of
 *  AIPlaysAll_Setup.cpp.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CollectionRoom_H
#define PokemonAutomation_AIPlaysAll_CollectionRoom_H


//  The pictures of all Pokemon, cut out of the one large picture of the
//  resources: reading that takes a moment, so it is done on the side. They are
//  kept as long as a room shows them.
class SpeciesPictures{
public:
    static constexpr int SIZE = 64;
    static constexpr int COLUMNS = 32;

    static std::shared_ptr<SpeciesPictures> get(){
        static std::weak_ptr<SpeciesPictures> kept;
        std::shared_ptr<SpeciesPictures> pictures = kept.lock();
        if (pictures == nullptr){
            pictures = std::make_shared<SpeciesPictures>();
            kept = pictures;
            std::thread([pictures]{
                try{
                    pictures->read();
                }catch (...){
                    //  Without the resources there are no pictures.
                }
                pictures->m_done.store(true, std::memory_order_release);
            }).detach();
        }
        return pictures;
    }
    bool done() const{
        return m_done.load(std::memory_order_acquire);
    }
    //  False: there is no picture (yet).
    bool draw(QPainter& painter, const std::string& slug, const QRectF& r) const{
        if (!done() || m_all.isNull()){
            return false;
        }
        const int number = Collection::CollectionData::instance().number(slug);
        if (number <= 0 || number > (int)m_there.size() || !m_there[(size_t)number - 1]){
            return false;
        }
        painter.drawImage(r, m_all, QRectF((number - 1) % COLUMNS * SIZE, (number - 1) / COLUMNS * SIZE, SIZE, SIZE));
        return true;
    }

private:
    //  A species with forms has no picture of its own name: the first of its
    //  forms is the usual one.
    static const JsonValue* find(const JsonObject& places, const std::vector<std::string>& names, const std::string& slug){
        for (const std::string& name : {slug, slug + "-male"}){
            if (const JsonValue* place = places.get_value(name); place != nullptr){
                return place;
            }
        }
        for (const std::string& name : names){
            if (name.size() > slug.size() && name.compare(0, slug.size() + 1, slug + "-") == 0 && name.find("-shiny") == std::string::npos){
                return places.get_value(name);
            }
        }
        return nullptr;
    }
    void read(){
        const std::string folder = RESOURCE_PATH() + "Pokemon/";
        const JsonValue json = load_json_file(folder + "AllHomeSprites.json");
        const JsonObject* places = json.to_object() == nullptr ? nullptr : json.to_object()->get_object("spriteLocations");
        const QImage sheet(QString::fromStdString(folder + "AllHomeSprites.png"));
        if (places == nullptr || sheet.isNull()){
            return;
        }
        std::vector<std::string> names;
        for (const auto& item : *places){
            names.push_back(item.first);
        }
        std::sort(names.begin(), names.end());
        const std::vector<std::string>& national = Collection::CollectionData::instance().national();
        QImage all(COLUMNS * SIZE, ((int)national.size() + COLUMNS - 1) / COLUMNS * SIZE, QImage::Format_ARGB32_Premultiplied);
        all.fill(Qt::transparent);
        m_there.assign(national.size(), false);
        QPainter painter(&all);
        for (size_t c = 0; c < national.size(); c++){
            const JsonValue* place = find(*places, names, national[c]);
            const JsonObject* at = place == nullptr ? nullptr : place->to_object();
            if (at == nullptr){
                continue;
            }
            const int x = (int)at->get_integer_default("left");
            const int y = (int)at->get_integer_default("top");
            painter.drawImage(QPoint((int)c % COLUMNS * SIZE, (int)c / COLUMNS * SIZE), sheet, QRect(x, y, SIZE, SIZE));
            m_there[c] = true;
        }
        painter.end();
        m_all = std::move(all);
    }

    std::atomic<bool> m_done{false};
    QImage m_all;
    std::vector<bool> m_there;
};


class CollectionRoom : public Room{
public:
    //  "game": the key of the game to show first ("PokemonFRLG"); empty: all.
    CollectionRoom(Canvas& canvas, const QString& game)
        : m_canvas(canvas)
        , m_data(Collection::CollectionData::instance())
        , m_pictures(SpeciesPictures::get())
    {
        if (canvas.test_mode()){
            sample();
        }else{
            Collection::import_known();
        }
        read();
        for (size_t c = 0; c < m_entries.size(); c++){
            if (!game.isEmpty() && m_entries[c].game->key == game.toStdString() && (m_entry < 0 || (m_entries[c].own && !m_entries[(size_t)m_entry].own))){
                m_entry = (int)c;
            }
        }
        make();
        canvas.set_focus_id(row_id(m_entry));
    }
    virtual const char* name() const override{
        return "collection";
    }
    virtual const char* arm() const override{
        return "games";
    }
    virtual void step(double dt) override{
        Room::step(dt);
        m_scroll.step(dt, 16.0);
        m_list_scroll.step(dt, 16.0);
        m_side_scroll.step(dt, 16.0);
        m_wait += dt;
        if (m_wait > 5){
            m_wait = 0;
            if (read()){
                make();
            }
        }
    }
    virtual bool calm(double t) const override{
        return t > 0.6 && m_pictures->done() && m_scroll.value == m_scroll.target &&
            m_list_scroll.value == m_list_scroll.target && m_side_scroll.value == m_side_scroll.target;
    }
    virtual double calm_interval() const override{
        return 1.0;
    }
    virtual QString state() const override{
        const size_t step = first_program();
        return "game=" + (m_entry < 0 ? QString("all") : QString::fromStdString(m_entries[(size_t)m_entry].version)) +
            ";have=" + QString::number(m_have) + ";of=" + QString::number(m_dex.size()) + ";shown=" + QString::number(m_shown.size()) +
            ";pick=" + QString::fromStdString(m_pick) + ";steps=" + QString::number(m_steps.size()) +
            ";first=" + (step < m_steps.size() ? QString::fromStdString(m_steps[step].way.program) : QString()) +
            ";pictures=" + (m_pictures->done() ? "1" : "0");
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "csearch-clear"){
            set_query(QString());
        }else if (id == "room-back"){
            escape_pressed(canvas);
        }else if (id.startsWith("cgame:")){
            m_entry = id == "cgame:all" ? -1 : id.mid(6).toInt();
            m_pick.clear();
            m_step = NONE;
            m_query.clear();
            m_scroll.jump(0);
            m_side_scroll.jump(0);
            make();
        }else if (id.startsWith("cversion:")){
            choose_version(id.mid(9).toStdString());
        }else if (id.startsWith("cshow:")){
            m_show = id.mid(6);
            m_step = NONE;
            m_scroll.jump(0);
            make_shown();
        }else if (id.startsWith("cstep:")){
            const size_t step = (size_t)id.mid(6).toInt();
            m_step = m_step == step ? NONE : step;
            m_query.clear();
            m_scroll.jump(0);
            make_shown();
        }else if (id == "cstep-clear"){
            m_step = NONE;
            m_scroll.jump(0);
            make_shown();
        }else if (id.startsWith("mon:")){
            pick(id.mid(4).toStdString());
        }else if (id == "mon-close"){
            pick(std::string());
        }else if (id == "mon-have" && m_entry >= 0 && !m_pick.empty()){
            const Entry& entry = m_entries[(size_t)m_entry];
            Collection::mark(entry.save_id(), m_pick, entry.owned.count(m_pick) == 0);
            read();
            make();
        }else if (id == "cgo"){
            const size_t step = m_step < m_steps.size() && m_steps[m_step].program != nullptr ? m_step : first_program();
            if (step < m_steps.size()){
                open(canvas, m_steps[step]);
            }
        }else if (id.startsWith("way:")){
            const size_t way = (size_t)id.mid(4).toInt();
            if (way < m_ways.size()){
                open(canvas, m_ways[way]);
            }
        }else if (id == "ctrade"){
            //  (The list there says with what it is traded, and what to get first.)
            canvas.go_room(m_entry < 0 ? QString("trade") : "trade:" + QString::fromStdString(m_entries[(size_t)m_entry].game->key));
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
        }else if (!m_pick.empty()){
            pick(std::string());
        }else if (m_step != NONE){
            activate(canvas, "cstep-clear");
        }else{
            canvas.go_room("games");
        }
    }
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        const bool left = Kit::on_canvas(LEFT).contains(at);
        const bool right = Kit::on_canvas(RIGHT).contains(at);
        Smooth& scroll = left ? m_list_scroll : right ? m_side_scroll : m_scroll;
        const double most = left ? m_list_most : right ? m_side_most : m_most;
        scroll.target = std::max(0.0, std::min(most, scroll.target - delta / 120.0 * 96));
        return true;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        (void)t;
        Kit kit(canvas, painter);
        kit.title(T("Collection"), 560);
        GamesRoom::paint_field(kit, canvas, QRectF(876, 30, 420, 52), m_query, T("Search for a Pokémon"), "csearch", "csearch-clear");
        paint_games(canvas, kit);
        paint_dex(canvas, kit);
        kit.box(RIGHT, 18, kit.s.panel);
        if (m_pick.empty()){
            paint_plan(canvas, kit);
        }else{
            paint_species(canvas, kit);
        }
    }

private:
    static constexpr size_t NONE = (size_t)-1;
    static constexpr int COLUMNS = 6;
    static constexpr double STEP_X = 101;
    static constexpr double STEP_Y = 118;
    const QRectF LEFT{28, 100, 286, 792};
    const QRectF GRID{326, 232, 614, 660};
    const QRectF RIGHT{956, 104, 340, 772};

    //  One game on one installation: a row at the left.
    struct Entry{
        const Collection::GameInfo* game = nullptr;
        std::string installation;
        std::string version;        //  never empty
        bool chosen = false;        //  the player (or a program) said which version it is
        bool own = true;            //  on this installation
        bool kept = false;          //  something is known of it
        std::set<std::string> owned;
        std::map<std::string, Collection::Species> species;
        size_t have = 0;
        size_t of = 0;

        Collection::SaveId save_id() const{
            return {installation, game->key, chosen ? version : std::string()};
        }
        Collection::Player player() const{
            return {game->key, version, owned};
        }
    };
    //  Something that can be done, with the program that does it.
    struct Act{
        Collection::Way way;
        std::vector<std::string> slugs;
        size_t entry = 0;
        const HomeProgram* program = nullptr;
    };

    static QString row_id(int entry){
        return entry < 0 ? QString("cgame:all") : "cgame:" + QString::number(entry);
    }
    QString installation_name(const std::string& id) const{
        for (const InstanceInfo& info : m_canvas.installations()){
            if (info.id.toStdString() == id){
                return instance_name_text(info);
            }
        }
        return T("Console %1").arg(QString::fromStdString(id));
    }

    //  ---- what there is to show

    //  False: nothing changed since the last time.
    bool read(){
        const Collection::Store::Data data = Collection::Store::instance().read();
        const uint64_t number = Collection::Store::instance().number();
        if (m_read && number == m_number){
            return false;
        }
        m_read = true;
        m_number = number;
        const std::string was_game = m_entry < 0 ? std::string() : m_entries[(size_t)m_entry].game->key;
        const std::string was_version = m_entry < 0 ? std::string() : m_entries[(size_t)m_entry].version;
        const std::string was_installation = m_entry < 0 ? std::string() : m_entries[(size_t)m_entry].installation;
        const std::string own = m_canvas.own_id().toStdString();

        std::vector<Entry> kept;
        std::vector<Entry> empty;
        for (const Collection::GameInfo& game : m_data.games()){
            bool any = false;
            for (const auto& item : data.saves){
                const Collection::Save& save = item.second;
                if (save.id.game != game.key || save.species.empty()){
                    continue;
                }
                Entry entry;
                entry.game = &game;
                entry.installation = save.id.installation;
                entry.chosen = game.versions.size() == 1 || game.version(save.id.version) != nullptr;
                entry.version = game.version(save.id.version) != nullptr ? save.id.version : game.versions.front().id;
                entry.own = save.id.installation == own;
                entry.kept = true;
                entry.owned = save.owned();
                entry.species = save.species;
                any |= entry.own;
                kept.push_back(std::move(entry));
            }
            //  A version that was chosen, and has nothing yet.
            const auto version = data.versions.find({own, game.key});
            const bool chosen = version != data.versions.end() && game.version(version->second) != nullptr;
            const bool there = std::any_of(kept.begin(), kept.end(), [&](const Entry& entry){
                return entry.game == &game && entry.own && chosen && entry.version == version->second;
            });
            if (any && (!chosen || there)){
                continue;
            }
            Entry entry;
            entry.game = &game;
            entry.installation = own;
            entry.chosen = chosen || game.versions.size() == 1;
            entry.version = chosen ? version->second : game.versions.front().id;
            (chosen ? kept : empty).push_back(std::move(entry));
        }
        m_entries = std::move(kept);
        m_first_empty = m_entries.size();
        for (Entry& entry : empty){
            m_entries.push_back(std::move(entry));
        }
        m_everywhere.clear();
        for (Entry& entry : m_entries){
            m_everywhere.insert(entry.owned.begin(), entry.owned.end());
            const std::vector<std::string> dex = entry.game->version(entry.version)->slugs();
            entry.of = dex.size();
            entry.have = (size_t)std::count_if(dex.begin(), dex.end(), [&](const std::string& slug){ return entry.owned.count(slug) != 0; });
        }
        //  The one that was open stays open; its version may have changed.
        if (!was_game.empty()){
            m_entry = -1;
            for (size_t c = 0; c < m_entries.size(); c++){
                const Entry& entry = m_entries[c];
                if (entry.game->key != was_game || entry.installation != was_installation){
                    continue;
                }
                if (m_entry < 0 || entry.version == (m_want_version.empty() ? was_version : m_want_version)){
                    m_entry = (int)c;
                }
            }
            m_want_version.clear();
        }
        return true;
    }

    const HomeProgram* find_program(const std::string& id) const{
        if (id.empty()){
            return nullptr;
        }
        const QString want = QString::fromStdString(id);
        for (const HomeProgram& program : m_canvas.request().programs){
            if (program.id == want && program.game >= 0){
                return &program;
            }
        }
        return nullptr;
    }
    //  The list for what is shown: its species, what is missing and what to do.
    void make(){
        m_lists.clear();
        m_dex.clear();
        m_steps.clear();
        if (m_entry < 0){
            m_lists.push_back({std::string(), m_data.national()});
        }else{
            const Entry& entry = m_entries[(size_t)m_entry];
            m_lists = entry.game->version(entry.version)->lists;
        }
        std::set<std::string> seen;
        for (const Collection::DexList& list : m_lists){
            for (const std::string& slug : list.slugs){
                if (seen.insert(slug).second){
                    m_dex.push_back(slug);
                }
            }
        }
        m_owned = m_entry < 0 ? m_everywhere : m_entries[(size_t)m_entry].owned;
        m_have = (size_t)std::count_if(m_dex.begin(), m_dex.end(), [&](const std::string& slug){ return m_owned.count(slug) != 0; });

        const bool home = m_entry >= 0 && m_entries[(size_t)m_entry].game->key == Collection::HOME_KEY;
        if (m_entry >= 0 && !home){
            const Entry& entry = m_entries[(size_t)m_entry];
            for (Collection::Step& step : Collection::plan(m_data, entry.player())){
                m_steps.push_back({step.way, std::move(step.slugs), (size_t)m_entry, find_program(step.way.program)});
            }
        }else{
            make_steps_of_all();
        }
        if (m_step >= m_steps.size()){
            m_step = NONE;
        }
        make_shown();
        make_ways();
    }
    //  Over all games that the player has: what each of them can do for what is
    //  missing, and what none of them has.
    void make_steps_of_all(){
        std::set<std::string> missing;
        for (const std::string& slug : m_dex){
            if (m_owned.count(slug) == 0){
                missing.insert(slug);
            }
        }
        std::vector<Act> all;
        for (size_t c = 0; c < m_first_empty; c++){
            const Entry& entry = m_entries[c];
            if (entry.game->key == Collection::HOME_KEY){
                continue;
            }
            for (Collection::Step& step : Collection::plan(m_data, entry.player())){
                if (step.way.kind < Collection::Way::Kind::CHOICE){
                    all.push_back({step.way, std::move(step.slugs), c, find_program(step.way.program)});
                }
            }
        }
        while (!missing.empty()){
            //  The best way first, and of those the one that gets the most.
            size_t best = NONE;
            std::vector<std::string> gets;
            for (size_t c = 0; c < all.size(); c++){
                std::vector<std::string> some;
                for (const std::string& slug : all[c].slugs){
                    if (missing.count(slug) != 0){
                        some.push_back(slug);
                    }
                }
                if (some.empty()){
                    continue;
                }
                if (best == NONE || all[c].way.kind < all[best].way.kind || (all[c].way.kind == all[best].way.kind && some.size() > gets.size())){
                    best = c;
                    gets = std::move(some);
                }
            }
            if (best == NONE){
                break;
            }
            for (const std::string& slug : gets){
                missing.erase(slug);
            }
            //  (A program that looks for several is told to look for these only.)
            Act act = all[best];
            if (gets.size() != act.slugs.size()){
                Collection::Player player = m_entries[act.entry].player();
                for (const std::string& slug : act.slugs){
                    if (std::find(gets.begin(), gets.end(), slug) == gets.end()){
                        player.owned.insert(slug);
                    }
                }
                for (Collection::Step& step : Collection::plan(m_data, player)){
                    if (step.way.kind == act.way.kind && step.way.program == act.way.program){
                        act.way = step.way;
                    }
                }
                act.slugs = std::move(gets);
            }
            m_steps.push_back(std::move(act));
        }
        if (!missing.empty()){
            Act act;
            act.way.kind = Collection::Way::Kind::OTHER_GAME;
            for (const std::string& slug : m_dex){
                if (missing.count(slug) != 0){
                    act.slugs.push_back(slug);
                }
            }
            act.entry = NONE;
            m_steps.push_back(std::move(act));
        }
    }
    void make_shown(){
        m_shown.clear();
        const QString query = plain(m_query);
        const std::vector<std::string>* step = m_step < m_steps.size() ? &m_steps[m_step].slugs : nullptr;
        std::set<std::string> seen;
        for (const Collection::DexList& list : m_lists){
            bool first = true;
            for (const std::string& slug : list.slugs){
                const bool have = m_owned.count(slug) != 0;
                if (!query.isEmpty()){
                    if (!plain(Collection::species_name(slug)).contains(query) && QString::number(m_data.number(slug)) != query){
                        continue;
                    }
                }else if (step != nullptr){
                    if (std::find(step->begin(), step->end(), slug) == step->end()){
                        continue;
                    }
                }else if ((m_show == "missing" && have) || (m_show == "have" && !have)){
                    continue;
                }
                //  (One Pokemon can be in two lists of a game: once is enough.)
                if (!seen.insert(slug).second){
                    continue;
                }
                m_shown.push_back({slug, first && m_lists.size() > 1 ? list.name : std::string()});
                first = false;
            }
        }
        //  Where each of them comes: a list starts with its name, on a new row.
        double y = 0;
        int column = 0;
        for (Shown& one : m_shown){
            if (!one.head.empty()){
                if (column > 0){
                    y += STEP_Y;
                    column = 0;
                }
                one.head_y = y;
                y += HEAD_Y;
            }
            one.column = column;
            one.y = y;
            if (++column == COLUMNS){
                column = 0;
                y += STEP_Y;
            }
        }
        m_most = std::max(0.0, y + (column > 0 ? STEP_Y : 0) + 12 - GRID.height());
        m_scroll.target = std::min(m_scroll.target, m_most);
    }
    //  What can be done for the one that is picked, in the game that is shown or
    //  in all that the player has.
    void make_ways(){
        m_ways.clear();
        if (m_pick.empty()){
            return;
        }
        auto add = [&](size_t index, size_t most){
            const Entry& entry = m_entries[index];
            size_t added = 0;
            for (Collection::Way& way : Collection::ways_to(m_data, entry.player(), m_pick)){
                if (added++ < most){
                    m_ways.push_back({way, {m_pick}, index, find_program(way.program)});
                }
            }
        };
        const bool home = m_entry >= 0 && m_entries[(size_t)m_entry].game->key == Collection::HOME_KEY;
        if (m_entry >= 0 && !home){
            add((size_t)m_entry, 4);
            return;
        }
        for (size_t c = 0; c < m_first_empty; c++){
            const Collection::VersionInfo* version = m_entries[c].game->version(m_entries[c].version);
            if (m_entries[c].game->key != Collection::HOME_KEY && version->obtainable(m_pick)){
                add(c, 1);
            }
        }
        std::stable_sort(m_ways.begin(), m_ways.end(), [](const Act& a, const Act& b){ return a.way.kind < b.way.kind; });
        if (m_ways.size() > 4){
            m_ways.resize(4);
        }
    }
    //  The first step that a program does; m_steps.size(): none.
    size_t first_program() const{
        for (size_t c = 0; c < m_steps.size(); c++){
            if (m_steps[c].program != nullptr){
                return c;
            }
        }
        return m_steps.size();
    }

    //  ---- what the player does

    static QString plain(const QString& text){
        return text.toLower().simplified().replace(QChar(0xe9), QChar('e'));
    }
    void set_query(const QString& query){
        m_query = query;
        m_scroll.jump(0);
        make_shown();
    }
    void pick(const std::string& slug){
        m_pick = slug;
        m_side_scroll.jump(0);
        make_ways();
    }
    void choose_version(const std::string& version){
        if (m_entry < 0){
            return;
        }
        const Entry& entry = m_entries[(size_t)m_entry];
        m_want_version = version;
        Collection::set_version(entry.installation, entry.game->key, version);
        m_read = false;
        read();
        m_step = NONE;
        make();
    }
    bool move(Canvas& canvas, int key){
        if (!canvas.focus_id().startsWith("mon:")){
            if (canvas.focus_id().startsWith("cgame:") && (key == Qt::Key_Up || key == Qt::Key_Down)){
                const int at = canvas.focus_id() == "cgame:all" ? -1 : canvas.focus_id().mid(6).toInt();
                canvas.set_focus_id(row_id(std::clamp(at + (key == Qt::Key_Up ? -1 : 1), -1, (int)m_entries.size() - 1)));
                return true;
            }
            if (key != Qt::Key_Right || !canvas.focus_id().startsWith("cgame:") || m_shown.empty()){
                return false;
            }
            canvas.set_focus_id("mon:" + QString::fromStdString(m_shown.front().slug));
            m_scroll.target = 0;
            return true;
        }
        const std::string now = canvas.focus_id().mid(4).toStdString();
        size_t at = 0;
        while (at < m_shown.size() && m_shown[at].slug != now){
            at++;
        }
        if (at >= m_shown.size()){
            return false;
        }
        size_t to = at;
        if (key == Qt::Key_Left){
            if (m_shown[at].column == 0){
                canvas.set_focus_id(row_id(m_entry));
                return true;
            }
            to = at - 1;
        }else if (key == Qt::Key_Right){
            to = std::min(at + 1, m_shown.size() - 1);
        }else{
            //  The one above or below it, or the last of that row.
            const bool up = key == Qt::Key_Up;
            size_t c = at;
            while (up ? c > 0 : c + 1 < m_shown.size()){
                c += up ? (size_t)-1 : 1;
                if (m_shown[c].y == m_shown[at].y){
                    continue;
                }
                if (to != at && m_shown[c].y != m_shown[to].y){
                    break;
                }
                if (to == at || std::abs(m_shown[c].column - m_shown[at].column) < std::abs(m_shown[to].column - m_shown[at].column)){
                    to = c;
                }
            }
        }
        canvas.set_focus_id("mon:" + QString::fromStdString(m_shown[to].slug));
        const double y = m_shown[to].y;
        if (y - m_scroll.target < HEAD_Y){
            m_scroll.target = std::max(0.0, y - HEAD_Y);
        }else if (y + STEP_Y - m_scroll.target > GRID.height()){
            m_scroll.target = std::min(m_most, y + STEP_Y + 8 - GRID.height());
        }
        return true;
    }
    //  A program that plays keeps its own options: they cannot be filled in.
    bool plays_here(const Act& act) const{
        return act.entry < m_entries.size() && m_entries[act.entry].own && m_canvas.play_now().can_stop;
    }
    //  The page of its program, with the options filled in.
    void open(Canvas& canvas, const Act& act){
        if (act.program == nullptr || act.entry >= m_entries.size()){
            return;
        }
        const Entry& entry = m_entries[act.entry];
        if (!entry.own){
            canvas.open_console(QString::fromStdString(entry.installation), "collection:" + QString::fromStdString(entry.game->key));
            return;
        }
        if (plays_here(act)){
            canvas.go_room("stage");
            return;
        }
        if (!canvas.test_mode()){
            JsonValue& saved = PERSISTENT_SETTINGS().panels[act.way.program];
            if (saved.to_object() == nullptr){
                saved = JsonObject();
            }
            Collection::merge_options(*saved.to_object(), act.way.options);
            PERSISTENT_SETTINGS().write();
        }
        canvas.pick_program(act.program->game, act.program->name);
    }

    //  ---- drawing

    void paint_ball(Kit& kit, const QPointF& center, double radius, double alpha) const{
        const double old = kit.p.opacity();
        kit.p.setOpacity(old * alpha);
        kit.p.setPen(QPen(kit.s.mut, radius * 0.14));
        kit.p.setBrush(Qt::NoBrush);
        kit.p.drawEllipse(center, radius, radius);
        kit.p.drawLine(QPointF(center.x() - radius, center.y()), QPointF(center.x() - radius * 0.3, center.y()));
        kit.p.drawLine(QPointF(center.x() + radius * 0.3, center.y()), QPointF(center.x() + radius, center.y()));
        kit.p.drawEllipse(center, radius * 0.3, radius * 0.3);
        kit.p.setOpacity(old);
    }
    void paint_one(Kit& kit, const std::string& slug, const QRectF& r, double alpha) const{
        const double old = kit.p.opacity();
        kit.p.setOpacity(old * alpha);
        const bool smooth = kit.p.testRenderHint(QPainter::SmoothPixmapTransform);
        kit.p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const bool there = m_pictures->draw(kit.p, slug, r);
        kit.p.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
        kit.p.setOpacity(old);
        if (!there){
            paint_ball(kit, r.center(), r.width() * 0.3, 0.6);
        }
    }

    void paint_games(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        kit.p.save();
        kit.p.setClipRect(LEFT, Qt::IntersectClip);
        double y = LEFT.top() + 8 - m_list_scroll.value;
        const double start = y;
        auto row = [&](const QString& id, bool on, const QPixmap* picture, const QString& name, const QString& more, size_t have, size_t of){
            const QRectF r(36, y, 270, 66);
            y += 72;
            if (r.bottom() < LEFT.top() || r.top() > LEFT.bottom()){
                return;
            }
            const bool over = kit.hit(id, r.intersected(LEFT));
            if (on || over || have > 0){
                kit.box(r, 14, on ? s.ctl : over ? with_alpha(s.ctl, 0.6) : s.panel);
            }
            const QRectF art(r.left() + 9, r.top() + 11, 58, 44);
            if (picture != nullptr && !picture->isNull()){
                kit.picture(*picture, art, 8, have > 0 || on ? 1.0 : 0.55);
            }else{
                paint_ball(kit, art.center(), 19, 1.0);
            }
            const double x = art.right() + 12;
            const double room = r.right() - 12 - x;
            kit.text(name, x, r.top() + 20, 16, 600, have > 0 || on ? s.tx : s.mut, Qt::AlignLeft, room);
            const double count_w = text_width(ui_font(13.5, 500), T("%1 of %2").arg(have).arg(of));
            kit.text(T("%1 of %2").arg(have).arg(of), r.right() - 12, r.top() + 40, 13.5, 500, s.mut, Qt::AlignRight);
            if (!more.isEmpty()){
                kit.text(more, x, r.top() + 40, 13.5, 500, s.dim, Qt::AlignLeft, room - count_w - 8);
            }
            kit.bar(QRectF(x, r.bottom() - 13, room, 5), of == 0 ? 0 : (double)have / (double)of, have == of ? NEW_OK : NEW_BLUE);
            kit.focus(id, r, 14);
        };
        const std::vector<std::string>& national = m_data.national();
        row("cgame:all", m_entry < 0, nullptr, T("All games together"), QString(),
            (size_t)std::count_if(national.begin(), national.end(), [&](const std::string& slug){ return m_everywhere.count(slug) != 0; }), national.size());
        for (size_t c = 0; c < m_entries.size(); c++){
            const Entry& entry = m_entries[c];
            if (c == m_first_empty){
                kit.text(T("Other games"), 40, y + 16, 14.5, 600, s.mut, Qt::AlignLeft, 260);
                y += 34;
            }
            const int game = game_of(entry);
            const QPixmap* picture = game < 0 ? nullptr : &game_picture(canvas.request().games[(size_t)game].name);
            row(row_id((int)c), m_entry == (int)c, picture,
                entry.chosen ? Collection::version_name(*entry.game, entry.version) : QString::fromStdString(entry.game->name),
                entry.own ? QString() : installation_name(entry.installation), entry.have, entry.of);
        }
        m_list_most = std::max(0.0, y - start + 16 - LEFT.height());
        kit.p.restore();
    }
    //  The tile of a game in the list of games: that of its programs.
    int game_of(const Entry& entry) const{
        const auto found = m_tiles.find(entry.game);
        if (found != m_tiles.end()){
            return found->second;
        }
        int out = -1;
        const QString start = QString::fromStdString(entry.game->key) + ":";
        for (const HomeProgram& program : m_canvas.request().programs){
            if (program.game >= 0 && program.id.startsWith(start)){
                out = program.game;
                break;
            }
        }
        if (out >= 0 || !m_canvas.request().programs.empty()){
            m_tiles[entry.game] = out;
        }
        return out;
    }

    void paint_dex(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        const double left = GRID.left() + 4;
        const double right = left + COLUMNS * STEP_X - 6;
        const Entry* entry = m_entry < 0 ? nullptr : &m_entries[(size_t)m_entry];
        double room = right - left;
        if (entry != nullptr && entry->game->versions.size() > 1){
            std::vector<std::pair<QString, QString>> versions;
            double w = 8;
            for (const Collection::VersionInfo& version : entry->game->versions){
                versions.emplace_back("cversion:" + QString::fromStdString(version.id), QString::fromStdString(version.name));
                w += text_width(ui_font(17, 600), versions.back().second) + 40;
            }
            //  Long names, and the five of the DS, get a row of their own.
            if (w > 360){
                paint_versions(canvas, kit, *entry, left, right);
            }else{
                kit.segment(versions, entry->chosen ? "cversion:" + QString::fromStdString(entry->version) : QString(), right - w, 104, 40);
            }
            room -= w > 360 ? 300 : w + 16;
        }
        kit.head(entry == nullptr ? T("All games together") : entry->chosen ? Collection::version_name(*entry->game, entry->version) : QString::fromStdString(entry->game->name),
            left, 124, 34, s.tx, room);

        const double count = kit.head(QString::number(m_have), left, 174, 34, m_have == m_dex.size() ? NEW_OK : s.tx);
        kit.text(T("of %1").arg(m_dex.size()), left + count + 10, 176, 17, 500, s.mut, Qt::AlignLeft, 130);
        const std::vector<std::pair<QString, QString>> shows{{"cshow:missing", T("Missing")}, {"cshow:have", T("Have")}, {"cshow:all", T("All")}};
        double shows_w = 8;
        for (const auto& show : shows){
            shows_w += text_width(ui_font(17, 600), show.second) + 40;
        }
        if (m_step < m_steps.size() && m_query.isEmpty()){
            const QString words = T("Back to the list");
            const double w = Kit::button_w(words, true);
            kit.button("cstep-clear", words, QRectF(right - w, 153, w, 42), Press::PLAIN, "back");
        }else{
            kit.segment(shows, m_query.isEmpty() ? "cshow:" + m_show : QString(), right - shows_w, 153);
        }
        kit.bar(QRectF(left, 210, right - left, 7), m_dex.empty() ? 0 : (double)m_have / (double)m_dex.size(), m_have == m_dex.size() ? NEW_OK : NEW_BLUE);

        kit.p.save();
        kit.p.setClipRect(GRID, Qt::IntersectClip);
        const double top = GRID.top() + 4 - m_scroll.value;
        for (const Shown& one : m_shown){
            if (!one.head.empty() && top + one.head_y + HEAD_Y > GRID.top() && top + one.head_y < GRID.bottom()){
                //  (Kanto is Kanto in every language.)
                const QString head = one.head == "Also in this game" ? T("Also in this game") : QString::fromStdString(one.head);
                kit.text(head, left, top + one.head_y + 16, 16, 600, s.mut, Qt::AlignLeft, right - left);
            }
            const QRectF r(left + one.column * STEP_X, top + one.y, STEP_X - 6, STEP_Y - 6);
            if (r.bottom() < GRID.top() || r.top() > GRID.bottom()){
                continue;
            }
            paint_card(canvas, kit, one.slug, r);
        }
        if (m_shown.empty()){
            const QString words =
                !m_query.isEmpty() ? T("No Pokémon of this list has \"%1\" in its name.").arg(m_query) :
                m_show == "missing" ? T("Nothing is missing here: you have them all!") :
                T("Nothing is known of this game yet. A program writes down what it catches, and a program that sorts your boxes writes down all that is in them. You can also pick a Pokémon and say that you have it.");
            kit.para(words, left + 8, GRID.top() + 24, right - left - 16, 18, s.mut, 26, 6);
        }
        kit.p.restore();
    }
    //  Versions that do not fit next to the name: small ones under each other.
    void paint_versions(Canvas& canvas, Kit& kit, const Entry& entry, double left, double right){
        (void)canvas;
        (void)left;
        const size_t count = entry.game->versions.size();
        const size_t in_row = count > 2 ? 3 : 1;
        const double w = 290.0 / (double)in_row;
        const double h = 22;
        for (size_t c = 0; c < count; c++){
            const Collection::VersionInfo& version = entry.game->versions[c];
            const QString id = "cversion:" + QString::fromStdString(version.id);
            const QRectF r(right - 290 + (double)(c % in_row) * w, 100 + (double)(c / in_row) * (h + 2), w - 4, h);
            const bool on = entry.chosen && version.id == entry.version;
            const bool over = kit.hit(id, r);
            kit.box(r, 8, on ? NEW_BLUE : over ? kit.s.ctl : kit.s.panel);
            kit.text(QString::fromStdString(version.name), r.center().x(), r.center().y(), 13.5, 600, on ? NEW_ON_BLUE : kit.s.mut, Qt::AlignHCenter, r.width() - 10);
            kit.focus(id, r, 8);
        }
    }
    void paint_card(Canvas& canvas, Kit& kit, const std::string& slug, const QRectF& r){
        (void)canvas;
        const Skin& s = kit.s;
        const QString id = "mon:" + QString::fromStdString(slug);
        const bool have = m_owned.count(slug) != 0;
        const bool over = kit.hit(id, r.intersected(GRID));
        const bool on = m_pick == slug;
        kit.box(r, 13, over || on ? s.ctl : s.panel, on ? NEW_BLUE : QColor(), 2);
        //  (In a list of both, what is missing is faint.)
        paint_one(kit, slug, QRectF(r.center().x() - 34, r.top() + 8, 68, 68), have || m_show == "missing" ? 1.0 : 0.38);
        const QString name = Collection::species_name(slug);
        kit.text(name, r.center().x(), r.bottom() - 17, Kit::fitted(name, 13.5, 600, r.width() - 10), 600, have || m_show == "missing" ? s.tx : s.mut, Qt::AlignHCenter, r.width() - 6);
        const Collection::Species known = known_of(slug);
        if (have){
            kit.p.setPen(Qt::NoPen);
            kit.p.setBrush(NEW_OK);
            kit.p.drawEllipse(QPointF(r.right() - 15, r.top() + 15), 9, 9);
            kit.icon("ok", r.right() - 15, r.top() + 15, 12, QColor(0x06, 0x26, 0x15), 3.4);
        }
        if (known.shiny > 0){
            kit.icon("star", r.left() + 16, r.top() + 15, 17, NEW_WARN, 2.2, true);
        }
        kit.focus(id, r, 13);
    }
    //  Of the game that is shown, or of all together.
    Collection::Species known_of(const std::string& slug) const{
        Collection::Species out;
        for (size_t c = 0; c < m_first_empty; c++){
            if (m_entry >= 0 && m_entry != (int)c){
                continue;
            }
            const auto found = m_entries[c].species.find(slug);
            if (found != m_entries[c].species.end()){
                out.boxes += found->second.boxes;
                out.shiny += found->second.shiny;
                out.caught |= found->second.caught;
            }
        }
        return out;
    }

    //  What a button or a line of it says.
    QString title_of(const Act& act) const{
        if (act.entry == NONE){
            return T("Not in your games");
        }
        if (!act.way.program.empty() && act.program == nullptr){
            //  (A program that this build does not have.)
            Collection::Way way;
            way.kind = act.way.kind == Collection::Way::Kind::EVOLVE ? act.way.kind : Collection::Way::Kind::IN_GAME;
            return Collection::way_title(way, QString());
        }
        return Collection::way_title(act.way, act.program == nullptr ? QString() : act.program->name);
    }
    QString names_of(const std::vector<std::string>& slugs, size_t most) const{
        QStringList names;
        for (size_t c = 0; c < slugs.size() && c < most; c++){
            names.append(Collection::species_name(slugs[c]));
        }
        return names.join(", ");
    }
    //  Under a button that opens a program.
    QString place_of(const Act& act) const{
        if (act.entry >= m_entries.size()){
            return QString();
        }
        const Entry& entry = m_entries[act.entry];
        const QString game = Collection::version_name(*entry.game, entry.version);
        return entry.own ? game : game + "  ·  " + installation_name(entry.installation);
    }

    void paint_plan(Canvas& canvas, Kit& kit){
        const Skin& s = kit.s;
        const double left = RIGHT.left() + 20;
        const double room = RIGHT.width() - 40;
        const size_t missing = m_dex.size() - m_have;
        kit.head(missing == 0 ? T("Complete!") : T("%1 to go").arg(missing), left, RIGHT.top() + 34, 30, missing == 0 ? NEW_OK : s.tx, room);

        const size_t first = m_step < m_steps.size() && m_steps[m_step].program != nullptr ? m_step : first_program();
        const bool program = first < m_steps.size();
        const QRectF list(RIGHT.left() + 8, RIGHT.top() + 62, RIGHT.width() - 16, RIGHT.height() - 62 - (program ? 146 : 16));
        kit.p.save();
        kit.p.setClipRect(list, Qt::IntersectClip);
        double y = list.top() + 4 - m_side_scroll.value;
        const double start = y;
        for (size_t c = 0; c < m_steps.size(); c++){
            const Act& act = m_steps[c];
            const bool on = m_step == c;
            //  The one that is open tells more.
            QString more = names_of(act.slugs, 12);
            if (on){
                more = act.entry == NONE ? T("None of your games here has them. Pick one of them to see which game does.") : Collection::way_words(m_data, act.way);
            }
            const QFont font = ui_font(13.5, 500);
            const int lines = std::min<int>(on ? 4 : 2, (int)wrap_text(font, more, room - 24).size());
            const bool place = m_entry < 0 || m_entries[(size_t)m_entry].game->key == Collection::HOME_KEY;
            const double h = 42 + lines * 18 + (place && act.entry != NONE ? 18 : 0);
            const QRectF r(list.left() + 4, y, list.width() - 8, h);
            y += h + 8;
            if (r.bottom() < list.top() || r.top() > list.bottom()){
                continue;
            }
            const QString id = "cstep:" + QString::number(c);
            const bool over = kit.hit(id, r.intersected(list));
            kit.box(r, 13, on || over ? s.ctl : s.bg, on ? NEW_BLUE : QColor(), 1.8);
            const QString count = QString::number(act.slugs.size());
            const double w = text_width(ui_font(16, 700), count);
            const bool ai = act.way.kind == Collection::Way::Kind::AI;
            kit.text(count, r.right() - 12, r.top() + 19, 16, 700, act.program != nullptr ? (ai ? NEW_AI : NEW_BLUE) : s.mut, Qt::AlignRight);
            const QString words = title_of(act);
            kit.text(words, r.left() + 12, r.top() + 19, Kit::fitted(words, 15.5, 600, r.width() - w - 36), 600, s.tx, Qt::AlignLeft, r.width() - w - 36);
            double at = r.top() + 33;
            if (place && act.entry != NONE){
                kit.text(place_of(act), r.left() + 12, at + 9, 13.5, 600, s.mut, Qt::AlignLeft, r.width() - 24);
                at += 18;
            }
            kit.para(more, r.left() + 12, at, r.width() - 24, 13.5, s.mut, 18, lines);
            kit.focus(id, r, 13);
        }
        if (m_steps.empty()){
            kit.para(m_first_empty == 0 && m_entry < 0
                    ? T("Nothing is known of your games yet. Pick the one that you play at the left, and its version.")
                    : T("You have every Pokémon of this list."),
                list.left() + 12, y, list.width() - 24, 16, s.mut, 23, 6);
        }
        m_side_most = std::max(0.0, y - start + 8 - list.height());
        kit.p.restore();

        if (!program){
            return;
        }
        //  The button that it is all about.
        const Act& act = m_steps[first];
        const double top = RIGHT.bottom() - 134;
        const bool plays = plays_here(act);
        const bool many = act.way.many || act.way.kind == Collection::Way::Kind::AI;
        const QString what = many ? T("%1, for %2 Pokémon").arg(act.program->name).arg(act.slugs.size())
            : T("%1, first for %2").arg(act.program->name, Collection::species_name(act.slugs.front()));
        kit.text(plays ? T("A program plays on this console now. Stop it first.") : what, left, top + 14, 14.5, 600, plays ? NEW_WARN : s.tx, Qt::AlignLeft, room);
        kit.text(m_entries[act.entry].own ? T("Its options are filled in; you press Start.") : T("It opens on %1.").arg(installation_name(m_entries[act.entry].installation)),
            left, top + 36, 13.5, 500, s.mut, Qt::AlignLeft, room);
        const QString words = m_step == first ? T("Catch these") : T("Catch what is missing");
        kit.button("cgo", words, QRectF(left, top + 54, room, 60), act.way.kind == Collection::Way::Kind::AI ? Press::AI : Press::BLUE, "play", true, Kit::fitted(words, 19, 600, room - 60));
        (void)canvas;
    }

    void paint_species(Canvas& canvas, Kit& kit){
        (void)canvas;
        const Skin& s = kit.s;
        const double left = RIGHT.left() + 20;
        const double room = RIGHT.width() - 40;
        const Entry* entry = m_entry < 0 ? nullptr : &m_entries[(size_t)m_entry];
        const bool home = entry != nullptr && entry->game->key == Collection::HOME_KEY;
        kit.p.save();
        kit.p.setClipRect(RIGHT.adjusted(4, 8, -4, -8), Qt::IntersectClip);
        double y = RIGHT.top() + 12 - m_side_scroll.value;
        const double start = y;

        const QRectF close(RIGHT.right() - 50, y + 2, 38, 38);
        const bool hot = kit.hit("mon-close", close);
        kit.icon("close", close.center().x(), close.center().y(), 18, hot ? s.tx : s.mut, 2.4);
        kit.focus("mon-close", close, 10);
        paint_one(kit, m_pick, QRectF(left - 4, y, 104, 104), 1.0);
        const QString name = Collection::species_name(m_pick);
        kit.head(name, left + 110, y + 40, 28, s.tx, room - 110 - (y + 40 < close.bottom() ? 30 : 0));
        kit.text("#" + QString::number(m_data.number(m_pick)), left + 110, y + 72, 15, 500, s.mut);
        y += 116;

        //  What the player has of it.
        const Collection::Species known = known_of(m_pick);
        const bool have = m_owned.count(m_pick) != 0;
        QString words = !have ? T("You do not have it yet.") : known.boxes > 0 ? T("In your boxes: %1").arg(known.boxes) : T("You had it: it is in the Pokédex.");
        if (known.shiny > 0){
            words += "  " + T("Shiny: %1").arg(known.shiny);
        }
        y = kit.para(words, left, y, room, 15.5, have ? NEW_OK : s.mut, 21, 3, 600) + 8;
        if (entry != nullptr){
            kit.text(T("I have this one"), left, y + 18, 15.5, 600, s.tx, Qt::AlignLeft, room - 70);
            kit.toggle("mon-have", left + room - 52, y + 18, have);
            y += 46;
        }
        //  Which of the player's games have it.
        QStringList mine;
        for (size_t c = 0; c < m_first_empty; c++){
            if ((int)c != m_entry && m_entries[c].owned.count(m_pick) != 0){
                mine.append(place_of({Collection::Way(), {}, c, nullptr}));
            }
        }
        if (!mine.isEmpty()){
            y = kit.para(T("You have it in: %1").arg(mine.join(", ")), left, y, room, 14.5, s.tx, 20, 3) + 8;
        }

        //  How to get it: what a program does is a button.
        if (!have || entry == nullptr || home){
            y = section(kit, T("How to get it"), left, y);
            bool trade = false;
            for (size_t c = 0; c < m_ways.size(); c++){
                const Act& act = m_ways[c];
                const bool ai = act.way.kind == Collection::Way::Kind::AI;
                if (entry == nullptr || home){
                    kit.text(place_of(act), left, y + 9, 14, 600, s.mut, Qt::AlignLeft, room);
                    y += 22;
                }
                if (act.program != nullptr){
                    const QString title = title_of(act);
                    kit.button("way:" + QString::number(c), title, QRectF(left, y, room, 46), ai ? Press::AI : c == 0 ? Press::BLUE : Press::PLAIN,
                        "play", !plays_here(act), Kit::fitted(title, 16, 600, room - 54));
                    y += 52;
                }else{
                    kit.text(title_of(act), left, y + 10, 15.5, 600, s.tx, Qt::AlignLeft, room);
                    y += 22;
                }
                y = kit.para(Collection::way_words(m_data, act.way), left, y, room, 14, s.mut, 19, 4) + 8;
                trade |= act.way.kind == Collection::Way::Kind::TRADE || act.way.kind == Collection::Way::Kind::OTHER_VERSION;
            }
            if (m_ways.empty()){
                y = kit.para(T("None of your games here has it."), left, y, room, 14.5, s.mut, 20, 2) + 8;
            }
            if (trade){
                kit.button("ctrade", T("Trade between two Switches"), QRectF(left, y, room, 46), Press::PLAIN, "swap", true,
                    Kit::fitted(T("Trade between two Switches"), 16, 600, room - 54));
                y += 56;
            }
        }
        if (entry != nullptr && !home){
            const std::vector<Collection::Record>& records = entry->game->version(entry->version)->records(m_pick);
            if (!records.empty()){
                y = section(kit, T("Where it is"), left, y);
                for (size_t c = 0; c < records.size() && c < 5; c++){
                    y = kit.para(Collection::record_words(*entry->game, records[c]), left, y, room, 14, s.tx, 19, 3) + 4;
                }
                y += 4;
            }
        }
        //  And the games that have it, when this one does not.
        const auto others = Collection::other_games(m_data, entry == nullptr ? std::string() : entry->game->key, m_pick);
        if (!others.empty()){
            QStringList names;
            for (const auto& other : others){
                names.append(QString::fromStdString(other.second->name));
            }
            y = section(kit, entry == nullptr ? T("Games that have it") : T("Other games that have it"), left, y);
            y = kit.para(names.join(", "), left, y, room, 14, s.mut, 19, 8) + 8;
        }
        m_side_most = std::max(0.0, y - start + 20 - RIGHT.height());
        kit.p.restore();
    }
    static double section(Kit& kit, const QString& words, double x, double y){
        kit.text(words, x, y + 14, 14.5, 700, kit.s.dim, Qt::AlignLeft, 300);
        return y + 30;
    }

    //  For the pictures of the tests: a player with a FireRed, a Violet on
    //  another console, and a HOME.
    void sample(){
        if (!is_test_run() || !Collection::saves().empty()){
            return;
        }
        const std::string own = m_canvas.own_id().toStdString();
        auto some = [&](const char* game, const char* version, size_t of, size_t skip, size_t most){
            std::set<std::string> out;
            const std::vector<std::string> dex = m_data.game(game)->version(version)->slugs();
            for (size_t c = 0; c < dex.size() && out.size() < most; c++){
                if (c % of != skip){
                    out.insert(dex[c]);
                }
            }
            return out;
        };
        Collection::set_version(own, "PokemonFRLG", "firered");
        Collection::registered({own, "PokemonFRLG", "firered"}, some("PokemonFRLG", "firered", 4, 3, 84));
        Collection::set_boxes({own, "PokemonFRLG", "firered"}, {{"charizard", {1, 0}}, {"pidgey", {6, 1}}, {"rattata", {3, 0}}}, false);
        Collection::set_version("2", "PokemonSV", "violet");
        Collection::registered({"2", "PokemonSV", "violet"}, some("PokemonSV", "violet", 3, 1, 190));
        Collection::set_boxes({"2", "PokemonSV", "violet"}, {{"fidough", {2, 2}}}, false);
        Collection::registered({own, Collection::HOME_KEY, "home"}, some(Collection::HOME_KEY, "home", 5, 2, 260));
    }

    struct Shown{
        std::string slug;
        std::string head;       //  the name of the list that starts with it
        double head_y = 0;
        double y = 0;
        int column = 0;
    };
    static constexpr double HEAD_Y = 34;

    Canvas& m_canvas;
    const Collection::CollectionData& m_data;
    const std::shared_ptr<SpeciesPictures> m_pictures;

    std::vector<Entry> m_entries;       //  first those with something in them
    size_t m_first_empty = 0;
    std::set<std::string> m_everywhere;
    bool m_read = false;
    uint64_t m_number = 0;
    double m_wait = 0;
    std::string m_want_version;
    mutable std::map<const Collection::GameInfo*, int> m_tiles;

    int m_entry = -1;                   //  -1: all games together
    std::vector<Collection::DexList> m_lists;
    std::vector<std::string> m_dex;
    std::set<std::string> m_owned;
    size_t m_have = 0;
    std::vector<Act> m_steps;
    std::vector<Shown> m_shown;
    std::vector<Act> m_ways;            //  for the one that is picked

    QString m_show = "missing";
    QString m_query;
    size_t m_step = NONE;
    std::string m_pick;
    Smooth m_scroll;
    Smooth m_list_scroll;
    Smooth m_side_scroll;
    double m_most = 0;
    double m_list_most = 0;
    double m_side_most = 0;
};


#endif

/*  AIPlaysAll Pokemon Showdown: thinking ahead
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <mutex>
#include <utility>
#include "AIPlaysAll/AIPlaysAll_PoolThread.h"
#include "Showdown_Search.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


//  ---- Who stands better ----

namespace{

//  Fitted to who won some thousands of battles against itself; what hardly ever happened
//  there (Perish Song, Yawn, Sticky Web, Tailwind) has a guess.
const float WEIGHTS[Judge::COUNT] = {
    0.5f, 1.38f, -0.41f, 0.08f,
    -0.32f, -0.61f, -0.31f, -1.32f, -1.26f, -0.7f,
    0.8f, 0.2f, 0.34f, 0.31f, 0.1f, 0.05f,
    0.92f, -0.21f, -0.61f, -0.22f, -0.18f, -0.4f, -0.3f,
    -1.39f, -1.86f, -0.05f, -0.08f, 0.21f, 0.2f, 0.59f,
    0.8f, 0.29f,
    0.51f, -0.3f, 0.31f, 0.01f,
    1.04f, 0.97f,
};

//  How much more or less a stat is by its boost, as a power of 2.
const float STEPS[] = {-2, -1.8074f, -1.585f, -1.3219f, -1, -0.585f, 0, 0.585f, 1, 1.3219f, 1.585f, 1.8074f, 2};

float step(int boost){
    return STEPS[std::clamp(boost, -6, 6) + 6];
}

}

const float* Judge::weights_of(int){
    return WEIGHTS;
}


Judge::Judge(Battle& battle, const State& state, const float* other)
    : weights(other != nullptr ? other : weights_of(battle.dex().gen()))
{
    State now = state;
    now.phase = Phase::CHOOSE;
    for (Side& side : now.sides){
        for (Mon& mon : side.team){
            if (mon.build != nullptr){
                mon.hp = mon.build->max_hp;
                mon.status = Status::NONE;
            }
        }
        std::fill(std::begin(side.conditions), std::end(side.conditions), (uint8_t)0);
    }
    now.weather = Weather::NONE;
    now.terrain = Terrain::NONE;
    now.trick_room = now.gravity = now.magic_room = now.wonder_room = 0;
    for (int one = 0; one < 6; one++){
        for (int two = 0; two < 6; two++){
            if (now.sides[0].team[one].build == nullptr || now.sides[1].team[two].build == nullptr){
                continue;
            }
            battle.put_in(now, 0, one);
            battle.put_in(now, 1, two);
            now.sides[0].active.fresh = now.sides[1].active.fresh = false;
            now.sides[0].active.acts = now.sides[1].active.acts = 1;
            for (int side = 0; side < 2; side++){
                float best = 0;
                for (int slot = 0; slot < 4; slot++){
                    best = std::max(best, (float)battle.pressure(now, side, slot));
                }
                if (side == 0) m_share[0][one][two] = std::min(best, 1.0f);
                else m_share[1][two][one] = std::min(best, 1.0f);
            }
            m_faster[one][two] = battle.speed(now, 0) > battle.speed(now, 1);
        }
    }
}


void Judge::look(Battle& battle, State& state, float out[COUNT]) const{
    std::fill(out, out + COUNT, 0.0f);
    float hp[2][6];
    int living[2] = {0, 0};
    for (int side = 0; side < 2; side++){
        const float sign = side == 0 ? 1.0f : -1.0f;
        const auto add = [&](Feature feature, float value){ out[feature] += sign * value; };
        const Side& own = state.sides[side];
        const Active& active = own.active;
        float rocks = 0, spikes = 0;
        int bench = 0;
        for (int slot = 0; slot < 6; slot++){
            const Mon& mon = own.team[slot];
            hp[side][slot] = 0;
            if (mon.build == nullptr || mon.hp == 0){
                continue;
            }
            const bool out_there = slot == active.slot;
            const int whole = out_there && active.dynamax > 0 && mon.build->max_hp > 1 ? mon.build->max_hp * 2 : mon.build->max_hp;
            const float part = (float)mon.hp / (float)whole;
            hp[side][slot] = part;
            living[side]++;
            add(HP, part);
            add(HP_LOW, part * part);
            if (mon.item != I::NONE) add(ITEM, 1);
            switch (mon.status){
            case Status::BRN: add(BURN, part); break;
            case Status::PAR: add(PARALYSIS, part); break;
            case Status::SLP: add(SLEEP, part); break;
            case Status::FRZ: add(FROZEN, part); break;
            case Status::PSN: add(POISON, part); break;
            case Status::TOX: add(TOXIC, part); break;
            default: break;
            }
            if (!out_there && mon.item != I::heavydutyboots){
                const Build& build = *mon.build;
                const Dex& dex = battle.dex();
                bench++;
                rocks += (float)(dex.effectiveness(Type::ROCK, build.types[0]) * dex.effectiveness(Type::ROCK, build.types[1])) / 32.0f;
                if (build.types[0] != Type::FLYING && build.types[1] != Type::FLYING && build.ability != A::levitate) spikes += 1;
            }
        }
        add(ALIVE, (float)living[side]);
        const auto lies = [&](SideCondition c){ return own.conditions[(size_t)c]; };
        if (lies(SideCondition::STEALTH_ROCK) > 0) add(ROCKS, rocks);
        if (lies(SideCondition::SPIKES) > 0){
            static const float PARTS[] = {0, 0.125f, 0.1667f, 0.25f};
            add(SPIKES, spikes * PARTS[std::min<int>(lies(SideCondition::SPIKES), 3)]);
        }
        if (lies(SideCondition::TOXIC_SPIKES) > 0) add(TOXIC_SPIKES, spikes * (float)lies(SideCondition::TOXIC_SPIKES));
        if (lies(SideCondition::STICKY_WEB) > 0) add(WEB, spikes);
        const float screens = (float)(
            std::min<int>(lies(SideCondition::REFLECT), 5) + std::min<int>(lies(SideCondition::LIGHT_SCREEN), 5) + 2 * std::min<int>(lies(SideCondition::AURORA_VEIL), 5)
        );
        if (screens > 0) add(SCREENS, screens / 5);
        if (lies(SideCondition::TAILWIND) > 0) add(TAILWIND, (float)lies(SideCondition::TAILWIND) / 4);
        if (own.wish > 0 && living[side] > 0) add(WISH, 1);
        const Mon& mon = own.mon();
        if (!own.tera_used && battle.dex().gen() == 9 && !battle.dex().champions()) add(SPECIAL_LEFT, 1);
        if (!own.dynamax_used && battle.dex().gen() == 8) add(SPECIAL_LEFT, 1);
        if (mon.build == nullptr || mon.hp == 0){
            continue;
        }
        if (active.dynamax > 0) add(DYNAMAXED, (float)active.dynamax / 3);
        const float well = 0.4f + 0.6f * hp[side][active.slot];
        int physical = 0, special = 0;
        for (const M id : active.moves){
            const Move& move = battle.dex().move(id);
            if (id == M::NONE || move.status()) continue;
            (move.category == Category::PHYSICAL ? physical : special)++;
        }
        const float attacks = (float)std::max(1, physical + special);
        add(BOOST_ATK, step(active.boosts[ATK]) * well * (float)physical / attacks);
        add(BOOST_SPA, step(active.boosts[SPA]) * well * (float)special / attacks);
        add(BOOST_DEF, step(active.boosts[DEF]) * well);
        add(BOOST_SPD, step(active.boosts[SPD]) * well);
        add(BOOST_SPE, step(active.boosts[SPE]) * well);
        add(BOOST_AIM, (float)(active.boosts[ACC] + active.boosts[EVA]));
        if (active.has(Volatile::SUBSTITUTE)) add(SUBSTITUTE, 1);
        if (active.has(Volatile::LEECH_SEED) || active.has(Volatile::CURSE) || active.has(Volatile::SALT_CURE)) add(SEEDED, 1);
        if (active.confusion > 0) add(CONFUSED, 1);
        if (active.taunt > 0 || active.encore > 0 || active.disable > 0 || active.has(Volatile::TORMENT)) add(HINDERED, 1);
        if (active.has(Volatile::MUST_RECHARGE)) add(RECHARGE, 1);
        if (active.perish > 0 && bench > 0) add(PERISH, 1.0f / (float)active.perish);
        if (active.yawn > 0) add(YAWN, 1);
    }

    //  The two that stand there
    if (state.sides[0].mon().hp > 0 && state.sides[1].mon().hp > 0){
        float share[2] = {0, 0};
        for (int side = 0; side < 2; side++){
            for (int slot = 0; slot < 4; slot++){
                share[side] = std::max(share[side], (float)battle.pressure(state, side, slot));
            }
        }
        const bool first = battle.speed(state, 0) > battle.speed(state, 1);
        out[HITS] = std::min(share[0], 1.0f) - std::min(share[1], 1.0f);
        out[KNOCKS_OUT] = (share[0] >= 1 ? 1.0f : 0.0f) - (share[1] >= 1 ? 1.0f : 0.0f);
        out[FASTER] = first ? 1.0f : -1.0f;
        out[KNOCKS_OUT_FIRST] = first ? (share[0] >= 1 ? 1.0f : 0.0f) : (share[1] >= 1 ? -1.0f : 0.0f);
    }

    //  Everybody against everybody: who beats whom from here?
    if (living[0] > 0 && living[1] > 0){
        float duels = 0;
        float best[2][6];
        for (int side = 0; side < 2; side++) std::fill(best[side], best[side] + 6, -1.0f);
        for (int one = 0; one < 6; one++){
            if (hp[0][one] <= 0) continue;
            for (int two = 0; two < 6; two++){
                if (hp[1][two] <= 0) continue;
                //  Turns that each needs. Who is faster needs half a turn less.
                const float a = hp[1][two] / std::max(m_share[0][one][two], 0.02f) + (m_faster[one][two] ? 0.0f : 0.5f);
                const float b = hp[0][one] / std::max(m_share[1][two][one], 0.02f) + (m_faster[one][two] ? 0.5f : 0.0f);
                const float score = (b - a) / (a + b);
                duels += score;
                best[0][two] = std::max(best[0][two], score);       //  The best answer of side 0 to "two".
                best[1][one] = std::max(best[1][one], -score);
            }
        }
        out[DUELS] = duels / (float)(living[0] * living[1]);
        float answers[2] = {0, 0};
        for (int slot = 0; slot < 6; slot++){
            if (hp[1][slot] > 0) answers[0] += best[0][slot] / (float)living[1];
            if (hp[0][slot] > 0) answers[1] += best[1][slot] / (float)living[0];
        }
        out[ANSWERS] = answers[0] - answers[1];
    }
}

double Judge::worth(Battle& battle, State& state) const{
    if (state.phase == Phase::END){
        return state.winner == 0 ? 1.0 : state.winner == 1 ? 0.0 : 0.5;
    }
    float found[COUNT];
    look(battle, state, found);
    double sum = 0;
    for (size_t c = 0; c < COUNT; c++){
        sum += (double)(weights[c] * found[c]);
    }
    return 1.0 / (1.0 + std::exp(-sum));
}


//  ---- The tree ----

namespace{

struct Option{
    double sum = 0;             //  Of what it gave the one that chooses it.
    uint32_t visits = 0;
    uint8_t choice = PASS;
};
struct Node{
    uint32_t begin = 0;         //  Of its options in the pool: first those of side 0.
    uint8_t count[2] = {0, 0};
    uint32_t visits = 0;
};

uint64_t mixed(uint64_t hash, uint64_t value){
    hash ^= value + 0x9E3779B97F4A7C15ull + (hash << 6) + (hash >> 2);
    hash *= 0xBF58476D1CE4E5B9ull;
    return hash ^ (hash >> 29);
}

//  Two states that look the same share a node: who is there, how much HP about, what they
//  can choose. The rest (the exact HP, how long a sleep lasts) is drawn anew every time.
uint64_t looks(const State& state, uint64_t hash){
    hash = mixed(hash, (uint64_t)state.phase | (uint64_t)state.choosers << 4 | (uint64_t)state.weather << 8 | (uint64_t)state.terrain << 16 |
        (uint64_t)(state.trick_room > 0) << 24 | (uint64_t)state.todo[0] << 32 | (uint64_t)state.todo[1] << 40);
    for (const Side& side : state.sides){
        const Active& active = side.active;
        uint64_t team = active.slot;
        for (const Mon& mon : side.team){
            const uint64_t part = mon.build == nullptr || mon.hp == 0 ? 0 : 1 + (uint64_t)mon.hp * 6 / mon.build->max_hp;
            team = team << 4 | std::min<uint64_t>(part, 15);
        }
        hash = mixed(hash, team);
        const Mon& mon = side.mon();
        uint64_t rest = (uint64_t)mon.status | (uint64_t)(mon.item != I::NONE) << 3 | (uint64_t)(active.dynamax > 0) << 4 | (uint64_t)mon.terastallized << 5 |
            (uint64_t)(active.taunt > 0) << 6 | (uint64_t)(active.encore > 0) << 7 | (uint64_t)(active.disable > 0) << 8 | (uint64_t)(active.throat_chop > 0) << 9 |
            (uint64_t)(active.bound > 0) << 10 | (uint64_t)(active.heal_block > 0) << 11 | (uint64_t)active.disabled << 16 | (uint64_t)active.encored << 32 |
            (uint64_t)active.choice << 48;
        hash = mixed(hash, rest);
        hash = mixed(hash, active.volatiles[0]);
        hash = mixed(hash, active.volatiles[1] | (uint64_t)active.locked << 32 | (uint64_t)active.ability << 48);
        uint64_t boosts = 0;
        for (const int8_t value : active.boosts){
            boosts = boosts << 4 | (uint64_t)(value + 6);
        }
        const uint8_t* pp = active.has(Volatile::TRANSFORMED) ? active.copied_pp : mon.pp;
        for (int slot = 0; slot < 4; slot++){
            boosts = boosts << 1 | (uint64_t)(pp[slot] == 0);
        }
        hash = mixed(hash, boosts);
        uint64_t lies = 0;
        for (const uint8_t value : side.conditions){
            lies = lies << 2 | std::min<uint64_t>(value, 3);
        }
        hash = mixed(hash, lies | (uint64_t)side.tera_used << 40 | (uint64_t)side.dynamax_used << 41 | (uint64_t)side.mega_used << 42 | (uint64_t)side.z_used << 43 |
            (uint64_t)(side.future > 0) << 44 | (uint64_t)(side.wish > 0) << 45);
    }
    return hash;
}


class Tree{
public:
    Tree(const Dex& dex, const State& root, int side, const std::vector<uint8_t>& options, const SearchSettings& settings, uint64_t seed, size_t most_nodes)
        : m_random(seed)
        , m_battle(dex, m_random)
        , m_root(root)
        , m_judge(m_battle, root, settings.weights)
        , m_explore(settings.explore)
        , m_most_nodes(most_nodes)
        , m_table(1024, {0, 0})
    {
        m_nodes.reserve(4096);
        m_options.reserve(65536);
        m_nodes.push_back(Node());
        open(m_nodes[0], m_root, side, &options);
    }

    void go(size_t times){
        for (size_t c = 0; c < times; c++){
            one();
        }
        m_done += times;
    }

    size_t done() const{ return m_done; }
    size_t nodes() const{ return m_nodes.size(); }
    const Option* options(int side, size_t& count) const{
        const Node& root = m_nodes[0];
        count = root.count[side];
        return &m_options[root.begin + (side == 0 ? 0 : root.count[0])];
    }

private:
    void open(Node& node, const State& state, int side = -1, const std::vector<uint8_t>* given = nullptr){
        node.begin = (uint32_t)m_options.size();
        for (int who = 0; who < 2; who++){
            uint8_t list[MAX_CHOICES];
            size_t count = 0;
            if (who == side && !given->empty()){
                for (const uint8_t choice : *given){
                    if (count < MAX_CHOICES) list[count++] = choice;
                }
            }else{
                count = m_battle.choices(state, who, list);
            }
            node.count[who] = (uint8_t)count;
            for (size_t c = 0; c < count; c++){
                Option option;
                option.choice = list[c];
                m_options.push_back(option);
            }
        }
    }

    size_t pick(const Option* options, size_t count, uint32_t visits){
        if (count == 1){
            return 0;
        }
        const double all = std::log((double)visits + 1);
        double best = -1;
        size_t found = 0;
        //  Those that were not tried yet come first, in any order.
        size_t fresh = 0;
        for (size_t c = 0; c < count; c++){
            if (options[c].visits == 0){
                fresh++;
                if (m_random.below((int)fresh) == 0) found = c;
            }
        }
        if (fresh > 0){
            return found;
        }
        for (size_t c = 0; c < count; c++){
            const double times = (double)options[c].visits;
            const double value = options[c].sum / times + m_explore * std::sqrt(all / times);
            if (value > best){
                best = value;
                found = c;
            }
        }
        return found;
    }

    uint32_t child(uint32_t node, uint8_t first, uint8_t second, const State& state){
        uint64_t key = looks(state, ((uint64_t)node << 16 | (uint64_t)first << 8 | second) * 0x94D049BB133111EBull);
        key += key == 0 ? 1 : 0;
        if ((m_used + 1) * 2 > m_table.size()){
            std::vector<std::pair<uint64_t, uint32_t>> old(m_table.size() * 2, {0, 0});
            old.swap(m_table);
            for (const auto& entry : old){
                if (entry.first != 0) *place(entry.first) = entry;
            }
        }
        std::pair<uint64_t, uint32_t>* entry = place(key);
        if (entry->first == key){
            return entry->second;
        }
        if (m_nodes.size() >= m_most_nodes){
            return 0;
        }
        entry->first = key;
        entry->second = (uint32_t)m_nodes.size();
        m_used++;
        m_nodes.push_back(Node());
        return entry->second;
    }
    std::pair<uint64_t, uint32_t>* place(uint64_t key){
        size_t at = key & (m_table.size() - 1);
        while (m_table[at].first != 0 && m_table[at].first != key){
            at = (at + 1) & (m_table.size() - 1);
        }
        return &m_table[at];
    }

    void one(){
        struct Step{
            uint32_t node;
            uint32_t options[2];
        };
        static constexpr size_t DEEPEST = 40;
        Step path[DEEPEST];
        size_t depth = 0;
        State state = m_root;
        uint32_t at = 0;
        double worth;
        while (true){
            if (state.phase == Phase::END || depth == DEEPEST){
                worth = m_judge.worth(m_battle, state);
                break;
            }
            if (m_nodes[at].count[0] == 0){
                open(m_nodes[at], state);
                worth = m_judge.worth(m_battle, state);
                break;
            }
            const Node& node = m_nodes[at];
            Step& step = path[depth++];
            step.node = at;
            step.options[0] = node.begin + (uint32_t)pick(&m_options[node.begin], node.count[0], node.visits);
            step.options[1] = node.begin + node.count[0] + (uint32_t)pick(&m_options[node.begin + node.count[0]], node.count[1], node.visits);
            const uint8_t first = m_options[step.options[0]].choice, second = m_options[step.options[1]].choice;
            m_battle.play(state, first, second);
            if (state.phase == Phase::END){
                worth = m_judge.worth(m_battle, state);
                break;
            }
            at = child(at, first, second, state);
            if (at == 0){
                worth = m_judge.worth(m_battle, state);     //  Full
                break;
            }
        }
        for (size_t c = 0; c < depth; c++){
            m_nodes[path[c].node].visits++;
            Option& one = m_options[path[c].options[0]];
            Option& two = m_options[path[c].options[1]];
            one.visits++;
            one.sum += worth;
            two.visits++;
            two.sum += 1 - worth;
        }
    }

    Random m_random;
    Battle m_battle;
    const State m_root;
    const Judge m_judge;
    const double m_explore;
    const size_t m_most_nodes;
    std::vector<Node> m_nodes;
    std::vector<Option> m_options;
    std::vector<std::pair<uint64_t, uint32_t>> m_table;
    size_t m_used = 0;
    size_t m_done = 0;
};

}


SearchResult search(
    const Dex& dex, const std::vector<State>& worlds, int side, const std::vector<uint8_t>& options,
    const SearchSettings& settings, const std::atomic<bool>* stop
){
    using Clock = std::chrono::steady_clock;
    SearchResult result;
    if (worlds.empty()){
        return result;
    }
    const auto end = Clock::now() + std::chrono::microseconds((int64_t)(settings.seconds * 1e6));
    const size_t threads = std::clamp<size_t>(settings.threads, 1, worlds.size());
    //  Some 200 bytes each: at most about 300 MB for all of them.
    const size_t most_nodes = std::min<size_t>(1500000 / worlds.size() + 1000, 400000);

    std::vector<Tried> tried;
    std::mutex lock;
    const auto work = [&](size_t thread){
        std::vector<std::unique_ptr<Tree>> trees;
        for (size_t c = thread; c < worlds.size(); c += threads){
            trees.push_back(std::make_unique<Tree>(dex, worlds[c], side, options, settings, settings.seed * 1000 + c, most_nodes));
        }
        bool going = true;
        while (going){
            for (std::unique_ptr<Tree>& tree : trees){
                tree->go(settings.iterations > 0 ? settings.iterations : 100);
                if (settings.iterations == 0 && Clock::now() >= end){
                    going = false;
                }
            }
            if (settings.iterations > 0 || (stop != nullptr && stop->load(std::memory_order_relaxed))){
                going = false;
            }
        }
        const std::lock_guard<std::mutex> guard(lock);
        for (const std::unique_ptr<Tree>& tree : trees){
            result.iterations += tree->done();
            result.nodes += tree->nodes();
            size_t count;
            const Option* found = tree->options(side, count);
            for (size_t c = 0; c < count; c++){
                auto entry = std::find_if(tried.begin(), tried.end(), [&](const Tried& one){ return one.choice == found[c].choice; });
                if (entry == tried.end()){
                    tried.push_back(Tried());
                    entry = tried.end() - 1;
                    entry->choice = found[c].choice;
                }
                //  Every world counts as much.
                const double part = tree->done() == 0 ? 0 : (double)found[c].visits / (double)tree->done();
                entry->share += part / (double)worlds.size();
                entry->worth += found[c].sum / (double)std::max<size_t>(tree->done(), 1) / (double)worlds.size();
            }
        }
    };
    std::vector<PoolThread> others;
    for (size_t c = 1; c < threads; c++){
        others.emplace_back([&work, c]{ work(c); });
    }
    work(0);
    for (PoolThread& thread : others){
        thread.join();
    }
    for (Tried& one : tried){
        one.worth = one.share > 0 ? one.worth / one.share : 0;
    }
    std::sort(tried.begin(), tried.end(), [](const Tried& a, const Tried& b){
        return a.share != b.share ? a.share > b.share : a.choice < b.choice;
    });
    result.tried = std::move(tried);
    return result;
}



}
}
}

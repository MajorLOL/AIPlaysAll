/*  AIPlaysAll Pokemon Showdown: the data of the games
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <mutex>
#include <utility>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/Exceptions.h"
#include "Showdown_Dex.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

const char* const TYPE_NAMES[TYPES] = {
    "Normal", "Fire", "Water", "Electric", "Grass", "Ice", "Fighting", "Poison", "Ground", "Flying",
    "Psychic", "Bug", "Rock", "Ghost", "Dragon", "Dark", "Steel", "Fairy", "Stellar",
    "???",
};

template <typename Value>
struct Word{
    const char* word;
    Value value;
};

const Word<Status> STATUSES[] = {
    {"brn", Status::BRN}, {"par", Status::PAR}, {"slp", Status::SLP}, {"frz", Status::FRZ}, {"psn", Status::PSN}, {"tox", Status::TOX},
};
const Word<Weather> WEATHERS[] = {
    {"sunnyday", Weather::SUN}, {"raindance", Weather::RAIN}, {"sandstorm", Weather::SAND}, {"hail", Weather::HAIL},
    {"snowscape", Weather::SNOW}, {"snow", Weather::SNOW},
};
const Word<Terrain> TERRAINS[] = {
    {"electricterrain", Terrain::ELECTRIC}, {"grassyterrain", Terrain::GRASSY}, {"mistyterrain", Terrain::MISTY},
    {"psychicterrain", Terrain::PSYCHIC},
};
const Word<SideCondition> SIDES[] = {
    {"reflect", SideCondition::REFLECT}, {"lightscreen", SideCondition::LIGHT_SCREEN}, {"auroraveil", SideCondition::AURORA_VEIL},
    {"safeguard", SideCondition::SAFEGUARD}, {"mist", SideCondition::MIST}, {"tailwind", SideCondition::TAILWIND},
    {"luckychant", SideCondition::LUCKY_CHANT}, {"stealthrock", SideCondition::STEALTH_ROCK}, {"spikes", SideCondition::SPIKES},
    {"toxicspikes", SideCondition::TOXIC_SPIKES}, {"stickyweb", SideCondition::STICKY_WEB},
};
const Word<Volatile> VOLATILES[] = {
    {"confusion", Volatile::CONFUSION}, {"flinch", Volatile::FLINCH}, {"substitute", Volatile::SUBSTITUTE},
    {"leechseed", Volatile::LEECH_SEED}, {"partiallytrapped", Volatile::TRAPPED_BY_MOVE},
    {"partialtrappinglock", Volatile::TRAPPED_BY_MOVE}, {"mustrecharge", Volatile::MUST_RECHARGE},
    {"lockedmove", Volatile::LOCKED_MOVE}, {"protect", Volatile::PROTECT}, {"kingsshield", Volatile::KINGS_SHIELD},
    {"spikyshield", Volatile::SPIKY_SHIELD}, {"banefulbunker", Volatile::BANEFUL_BUNKER}, {"obstruct", Volatile::OBSTRUCT},
    {"silktrap", Volatile::SILK_TRAP}, {"burningbulwark", Volatile::BURNING_BULWARK}, {"maxguard", Volatile::MAX_GUARD},
    {"endure", Volatile::ENDURE}, {"taunt", Volatile::TAUNT}, {"encore", Volatile::ENCORE}, {"disable", Volatile::DISABLE},
    {"torment", Volatile::TORMENT}, {"healblock", Volatile::HEAL_BLOCK}, {"yawn", Volatile::YAWN}, {"curse", Volatile::CURSE},
    {"nightmare", Volatile::NIGHTMARE}, {"attract", Volatile::ATTRACT}, {"focusenergy", Volatile::FOCUS_ENERGY},
    {"dragoncheer", Volatile::DRAGON_CHEER}, {"charge", Volatile::CHARGE}, {"aquaring", Volatile::AQUA_RING},
    {"ingrain", Volatile::INGRAIN}, {"magnetrise", Volatile::MAGNET_RISE}, {"smackdown", Volatile::SMACK_DOWN},
    {"saltcure", Volatile::SALT_CURE}, {"syrupbomb", Volatile::SYRUP_BOMB}, {"tarshot", Volatile::TAR_SHOT},
    {"destinybond", Volatile::DESTINY_BOND}, {"roost", Volatile::ROOST}, {"glaiverush", Volatile::GLAIVE_RUSH},
    {"octolock", Volatile::OCTOLOCK}, {"noretreat", Volatile::NO_RETREAT}, {"throatchop", Volatile::THROAT_CHOP},
    {"imprison", Volatile::IMPRISON}, {"magiccoat", Volatile::MAGIC_COAT}, {"minimize", Volatile::MINIMIZE},
    {"defensecurl", Volatile::DEFENSE_CURL}, {"stockpile", Volatile::STOCKPILE}, {"foresight", Volatile::FORESIGHT},
    {"miracleeye", Volatile::FORESIGHT}, {"gastroacid", Volatile::GASTRO_ACID}, {"powertrick", Volatile::POWER_TRICK},
    {"bide", Volatile::BIDE}, {"rage", Volatile::RAGE}, {"uproar", Volatile::UPROAR}, {"reflect", Volatile::REFLECT},
    {"lightscreen", Volatile::LIGHT_SCREEN}, {"mist", Volatile::MIST},
};
const Word<uint32_t> FLAGS[] = {
    {"contact", F_CONTACT}, {"protect", F_PROTECT}, {"sound", F_SOUND}, {"punch", F_PUNCH}, {"bite", F_BITE},
    {"bullet", F_BULLET}, {"powder", F_POWDER}, {"pulse", F_PULSE}, {"slicing", F_SLICING}, {"wind", F_WIND},
    {"recharge", F_RECHARGE}, {"charge", F_CHARGE}, {"heal", F_HEAL}, {"defrost", F_DEFROST}, {"reflectable", F_REFLECTABLE},
    {"bypasssub", F_BYPASS_SUB}, {"gravity", F_GRAVITY}, {"dance", F_DANCE}, {"futuremove", F_FUTURE},
    {"failencore", F_FAIL_ENCORE}, {"nosleeptalk", F_NO_SLEEPTALK}, {"failcopycat", F_FAIL_COPYCAT},
};

template <typename Value, size_t N>
Value find_word(const Word<Value> (&list)[N], const QString& word, Value otherwise){
    for (const Word<Value>& item : list){
        if (word == QLatin1String(item.word)){
            return item.value;
        }
    }
    return otherwise;
}

Type type_of(const QString& name){
    for (size_t c = 0; c < TYPES; c++){
        if (name == QLatin1String(TYPE_NAMES[c])){
            return (Type)c;
        }
    }
    return Type::NONE;
}

int stat_of(const QString& name){
    const char* const NAMES[] = {"atk", "def", "spa", "spd", "spe"};
    for (int c = 0; c < 5; c++){
        if (name == QLatin1String(NAMES[c])){
            return c;
        }
    }
    return -1;
}

void read_boosts(const QJsonValue& value, int8_t out[STATS]){
    const QJsonArray list = value.toArray();
    for (qsizetype c = 0; c < std::min<qsizetype>(list.size(), (qsizetype)STATS); c++){
        out[c] = (int8_t)list[c].toInt();
    }
}

Effect read_effect(const QJsonObject& object){
    Effect effect;
    if (object.contains("b")){
        effect.any = effect.has_boosts = true;
        read_boosts(object["b"], effect.boosts);
    }
    if (object.contains("s")){
        effect.any = true;
        effect.status = find_word(STATUSES, object["s"].toString(), Status::NONE);
    }
    if (object.contains("v")){
        effect.any = true;
        effect.volatile_status = find_word(VOLATILES, object["v"].toString(), Volatile::OTHER);
    }
    if (object.contains("c")){
        effect.any = true;
        effect.side = find_word(SIDES, object["c"].toString(), SideCondition::OTHER);
    }
    if (object.contains("w")){
        effect.any = true;
        effect.weather = find_word(WEATHERS, object["w"].toString(), Weather::NONE);
    }
    if (object.contains("te")){
        effect.any = true;
        effect.terrain = find_word(TERRAINS, object["te"].toString(), Terrain::NONE);
    }
    return effect;
}

void read_pair(const QJsonValue& value, uint8_t out[2]){
    const QJsonArray list = value.toArray();
    if (list.size() == 2){
        out[0] = (uint8_t)list[0].toInt();
        out[1] = (uint8_t)std::max(1, list[1].toInt());
    }
}

QJsonObject read_file(const QString& name){
    QFile file(":/aiplaysall/showdown/" + name);
    if (!file.open(QIODevice::ReadOnly)){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The data of Pokemon Showdown is missing: " + name.toStdString());
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    if (object.isEmpty()){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The data of Pokemon Showdown cannot be read: " + name.toStdString());
    }
    return object;
}

}


std::string to_showdown_id(const std::string& name){
    std::string id;
    for (char ch : name){
        if (ch >= 'A' && ch <= 'Z'){
            id += (char)(ch - 'A' + 'a');
        }else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            id += ch;
        }
    }
    return id;
}


namespace{
//  What an item does for the moves of one type is not in the data.
struct TypeItem{
    const char* item;
    Type type;
};
const TypeItem BOOSTS[] = {
    {"silkscarf", Type::NORMAL}, {"pinkbow", Type::NORMAL}, {"polkadotbow", Type::NORMAL}, {"charcoal", Type::FIRE},
    {"mysticwater", Type::WATER}, {"seaincense", Type::WATER}, {"waveincense", Type::WATER}, {"magnet", Type::ELECTRIC},
    {"miracleseed", Type::GRASS}, {"roseincense", Type::GRASS}, {"nevermeltice", Type::ICE}, {"blackbelt", Type::FIGHTING},
    {"poisonbarb", Type::POISON}, {"softsand", Type::GROUND}, {"sharpbeak", Type::FLYING}, {"twistedspoon", Type::PSYCHIC},
    {"oddincense", Type::PSYCHIC}, {"silverpowder", Type::BUG}, {"hardstone", Type::ROCK}, {"rockincense", Type::ROCK},
    {"spelltag", Type::GHOST}, {"dragonfang", Type::DRAGON}, {"dragonscale", Type::DRAGON}, {"blackglasses", Type::DARK},
    {"metalcoat", Type::STEEL}, {"fairyfeather", Type::FAIRY},
};
const TypeItem RESISTS[] = {
    {"chilanberry", Type::NORMAL}, {"occaberry", Type::FIRE}, {"passhoberry", Type::WATER}, {"wacanberry", Type::ELECTRIC},
    {"rindoberry", Type::GRASS}, {"yacheberry", Type::ICE}, {"chopleberry", Type::FIGHTING}, {"kebiaberry", Type::POISON},
    {"shucaberry", Type::GROUND}, {"cobaberry", Type::FLYING}, {"payapaberry", Type::PSYCHIC}, {"tangaberry", Type::BUG},
    {"chartiberry", Type::ROCK}, {"kasibberry", Type::GHOST}, {"habanberry", Type::DRAGON}, {"colburberry", Type::DARK},
    {"babiriberry", Type::STEEL}, {"roseliberry", Type::FAIRY},
};
}

struct Dex::Loader{
    Dex& dex;
    //  From the newest table down to this one; the later ones win.
    std::vector<QString> layers;

    explicit Loader(Dex& p_dex) : dex(p_dex){
        layers.push_back("9");
        if (dex.m_table == CHAMPIONS){
            layers.push_back("10");
        }
        for (int table = 8; table >= dex.gen() && !dex.champions(); table--){
            layers.push_back(QString::number(table));
        }
    }

    //  "make": gets the number and the object; an entry that does not exist in this table is not given.
    template <typename Make>
    void read(const QJsonObject& kind, std::unordered_map<std::string, uint16_t>& ids, size_t& count, Make make) const{
        const QJsonArray names = kind["ids"].toArray();
        const QJsonObject tables = kind["tables"].toObject();
        std::vector<QJsonObject> objects;
        for (const QString& layer : layers){
            objects.push_back(tables[layer].toObject());
        }
        count = (size_t)names.size() + 1;
        for (qsizetype c = 0; c < names.size(); c++){
            ids[names[c].toString().toStdString()] = (uint16_t)(c + 1);
        }
        for (qsizetype c = 0; c < names.size(); c++){
            const QString id = names[c].toString();
            QJsonValue value;
            for (const QJsonObject& object : objects){
                const auto found = object.constFind(id);
                if (found != object.constEnd()){
                    value = *found;
                }
            }
            if (value.isObject()){
                make((size_t)c + 1, id, value.toObject());
            }
        }
    }

    I item(const QJsonValue& id) const{
        const auto found = dex.m_item_ids.find(id.toString().toStdString());
        return found == dex.m_item_ids.end() ? I::NONE : (I)found->second;
    }
    M move(const QJsonValue& id) const{
        const auto found = dex.m_move_ids.find(id.toString().toStdString());
        return found == dex.m_move_ids.end() ? M::NONE : (M)found->second;
    }
    A ability(const QString& name) const{
        const auto found = dex.m_ability_ids.find(to_showdown_id(name.toStdString()));
        return found == dex.m_ability_ids.end() ? A::NONE : (A)found->second;
    }

    void read_move(Move& move, const QJsonObject& object) const{
        move.exists = true;
        move.name = object["n"].toString().toStdString();
        move.type = type_of(object["t"].toString());
        move.category = (Category)object["k"].toInt();
        const QString target = object["g"].toString();
        move.target =
            target == "self" || target == "allies" || target == "adjacentAllyOrSelf" ? Target::SELF :
            target == "foeSide" ? Target::FOE_SIDE :
            target == "allySide" || target == "allyTeam" ? Target::OWN_SIDE :
            target == "all" ? Target::ALL : Target::FOE;
        move.power = (int16_t)object["p"].toInt();
        move.accuracy = (uint8_t)object["a"].toInt(0);
        const int pp = object["u"].toInt();
        move.pp = (uint8_t)(object.contains("np") ? pp : dex.champions() ? (std::min(pp, 20) / 5 + 1) * 4 : dex.m_table <= 2 ? std::min(61, pp * 8 / 5) : pp * 8 / 5);
        move.priority = (int8_t)object["q"].toInt();
        for (const QString& flag : object["f"].toString().split(' ', Qt::SkipEmptyParts)){
            move.flags |= find_word(FLAGS, flag, (uint32_t)0);
        }
        const auto flag = [&](const char* key, uint32_t value){
            if (object.contains(QLatin1String(key))){
                move.flags |= value;
            }
        };
        flag("st", F_STALLING);
        flag("su", F_SLEEP_USABLE);
        flag("bp", F_BREAKS_PROTECT);
        flag("ia", F_IGNORE_ABILITY);
        flag("id", F_IGNORE_DEFENSIVE);
        flag("ie", F_IGNORE_EVASION);
        flag("th", F_THAWS_TARGET);
        move.crit_ratio = (int8_t)object["cr"].toInt(1);
        move.will_crit = (int8_t)object["wc"].toInt(-1);
        if (object.contains("h")){
            const QJsonArray hits = object["h"].toArray();
            move.hits_least = (uint8_t)hits[0].toInt(1);
            move.hits_most = (uint8_t)hits[1].toInt(1);
        }
        move.multi_accuracy = object.contains("ma");
        read_pair(object["d"], move.drain);
        read_pair(object["r"], move.recoil);
        read_pair(object["e"], move.heal);
        move.self_destruct = (uint8_t)object["x"].toInt();
        move.ohko = object.contains("o");
        if (object.contains("dm")){
            move.fixed_damage = object["dm"].isString() ? (int16_t)-1 : (int16_t)object["dm"].toInt();
        }
        if (object.contains("sw")){
            const QString pivot = object["sw"].toString();
            move.pivot = pivot == "copyvolatile" ? Move::Pivot::BATON_PASS : pivot == "shedtail" ? Move::Pivot::SHED_TAIL : Move::Pivot::YES;
        }
        move.drags = object.contains("fs");
        move.crash = object.contains("ch");
        move.half_recoil = object.contains("mb");
        move.ignores_immunity = object.contains("ii") && move.category != Category::STATUS;
        move.offense = (int8_t)stat_of(object["oo"].toString());
        move.defense = (int8_t)stat_of(object["od"].toString());
        move.foes_offense = object.contains("op");
        move.sheer_force = object.contains("sf");
        move.is_z = object.contains("z");
        move.is_max = object.contains("mx");
        move.z_power = (int16_t)object["zp"].toInt();
        move.max_power = (int16_t)object["mp"].toInt();
        read_boosts(object["zb"], move.z_boosts);
        move.effect = read_effect(object);
        move.self = read_effect(object["self"].toObject());
        if (object.contains("sb")){
            //  Boosts of the user after the move, once.
            move.self.any = move.self.has_boosts = true;
            read_boosts(object["sb"], move.self.boosts);
        }
        for (const QJsonValue& value : object["y"].toArray()){
            const QJsonObject line = value.toObject();
            Secondary secondary;
            secondary.chance = (uint8_t)line["z"].toInt(100);
            secondary.foe = read_effect(line);
            secondary.self = read_effect(line["self"].toObject());
            move.secondaries.push_back(secondary);
        }
        move.sheer_force = move.sheer_force || !move.secondaries.empty();
    }

    void load(const QJsonObject& root) const{
        const QJsonArray chart = root["charts"].toObject()[QString::number(dex.m_table)].toArray();
        for (size_t attack = 0; attack < TYPES; attack++){
            const QString row = chart[(qsizetype)attack].toString();
            for (size_t defend = 0; defend < TYPES; defend++){
                const char ch = (qsizetype)defend < row.size() ? row[(qsizetype)defend].toLatin1() : '0';
                dex.m_chart[attack][defend] = ch == '1' ? 4 : ch == '2' ? 1 : ch == '3' ? 0 : 2;
            }
        }
        //  (Typeless damage, and what has no second type.)
        for (size_t c = 0; c < TYPES; c++){
            dex.m_chart[(size_t)Type::NONE][c] = 2;
            dex.m_chart[c][(size_t)Type::NONE] = 2;
        }

        size_t count = 0;
        dex.m_abilities.resize((size_t)root["abilities"].toObject()["ids"].toArray().size() + 1);
        read(root["abilities"].toObject(), dex.m_ability_ids, count, [&](size_t index, const QString&, const QJsonObject& object){
            Ability& ability = dex.m_abilities[index];
            ability.exists = true;
            ability.name = object["n"].toString().toStdString();
            ability.breakable = object.contains("b");
            ability.cannot_suppress = object.contains("s");
        });

        dex.m_moves.resize((size_t)root["moves"].toObject()["ids"].toArray().size() + 1);
        read(root["moves"].toObject(), dex.m_move_ids, count, [&](size_t index, const QString&, const QJsonObject& object){
            dex.m_moves[index].id = (M)index;
            read_move(dex.m_moves[index], object);
        });

        //  The species need the items, and those the species: their names first.
        const QJsonArray species_names = root["species"].toObject()["ids"].toArray();
        for (qsizetype c = 0; c < species_names.size(); c++){
            dex.m_species_ids[species_names[c].toString().toStdString()] = (uint16_t)(c + 1);
        }
        dex.m_items.resize((size_t)root["items"].toObject()["ids"].toArray().size() + 1);
        read(root["items"].toObject(), dex.m_item_ids, count, [&](size_t index, const QString& id, const QJsonObject& object){
            Item& item = dex.m_items[index];
            item.exists = true;
            item.name = object["n"].toString().toStdString();
            item.berry = object.contains("b");
            item.choice = object.contains("c");
            item.fling = (int16_t)object["f"].toInt();
            item.type = object.contains("p") ? type_of(object["p"].toString()) : Type::NONE;
            if (object.contains("z")){
                item.z_crystal = true;
                item.type = type_of(object["zt"].toString());
                item.z_move = object["z"].isString() ? move(object["z"]) : M::NONE;
                item.z_from = move(object["zf"]);
            }
            if (id.endsWith("plate")){
                item.boosts = item.type;
            }
            if (id.endsWith("gem")){
                item.gem = Dex::find_type(id.left(id.size() - 3).toStdString());
            }
            for (const TypeItem& entry : BOOSTS){
                //  (Generation 2 has these two the wrong way round.)
                const bool swapped = id == QLatin1String(dex.m_table == 2 ? "dragonfang" : "dragonscale");
                if (id == QLatin1String(entry.item) && !swapped){
                    item.boosts = entry.type;
                }
            }
            for (const TypeItem& entry : RESISTS){
                if (id == QLatin1String(entry.item)){
                    item.resists = entry.type;
                }
            }
            const QJsonObject mega = object["m"].toObject();
            for (auto iter = mega.begin(); iter != mega.end(); ++iter){
                const auto from = dex.m_species_ids.find(to_showdown_id(iter.key().toStdString()));
                const auto to = dex.m_species_ids.find(to_showdown_id(iter.value().toString().toStdString()));
                if (from != dex.m_species_ids.end() && to != dex.m_species_ids.end()){
                    item.mega.emplace_back(from->second, to->second);
                }
            }
        });

        dex.m_species.resize((size_t)species_names.size() + 1);
        std::vector<std::pair<std::string, uint16_t>> aliases;
        read(root["species"].toObject(), dex.m_species_ids, count, [&](size_t index, const QString& id, const QJsonObject& object){
            Species& species = dex.m_species[index];
            species.exists = true;
            species.id = id.toStdString();
            species.name = object["n"].toString().toStdString();
            const QJsonArray types = object["t"].toArray();
            species.types[0] = type_of(types[0].toString());
            species.types[1] = types.size() > 1 ? type_of(types[1].toString()) : Type::NONE;
            const QJsonArray stats = object["b"].toArray();
            species.hp = (uint8_t)stats[0].toInt();
            for (int c = 0; c < 5; c++){
                species.stats[c] = (uint8_t)stats[c + 1].toInt();
            }
            species.weight = object["w"].toInt();
            species.nfe = object.contains("e");
            species.mega = object.contains("m");
            species.needs_item = item(object["i"]);
            species.gender = object["g"].toString() == "N" ? (uint8_t)'N' : (uint8_t)0;
            for (const QJsonValue& name : object["a"].toArray()){
                species.abilities.push_back(ability(name.toString()));
            }
            const auto base = dex.m_species_ids.find(object["o"].toString().toStdString());
            species.base = base == dex.m_species_ids.end() ? (uint16_t)index : base->second;
            for (const QJsonValue& name : object["c"].toArray()){
                aliases.emplace_back(name.toString().toStdString(), (uint16_t)index);
            }
        });
        for (const auto& alias : aliases){
            dex.m_species_ids.emplace(alias.first, alias.second);
        }
    }

    static void read_six(const QJsonValue& value, uint8_t out[6]){
        const QJsonArray list = value.toArray();
        for (int c = 0; c < 6; c++){
            out[c] = (uint8_t)(value.isArray() ? list[c].toInt() : value.toInt());
        }
    }
    void load_sets(const QJsonObject& object, const QJsonObject& natures, std::vector<std::vector<KnownSet>>& out) const{
        out.resize(dex.m_species.size());
        for (auto iter = object.begin(); iter != object.end(); ++iter){
            const auto species = dex.m_species_ids.find(iter.key().toStdString());
            if (species == dex.m_species_ids.end()){
                continue;
            }
            for (const QJsonValue& value : iter.value().toArray()){
                const QJsonArray line = value.toArray();
                KnownSet set;
                set.times = (uint32_t)line[0].toInt(1);
                set.level = (uint8_t)line[1].toInt(100);
                for (const QJsonValue& name : line[2].toArray()){
                    const M id = move(name);
                    if (id != M::NONE){
                        set.moves.push_back(id);
                    }
                }
                set.ability = ability(line[3].toString());
                set.item = item(line[4]);
                set.tera = line[5].isString() ? type_of(line[5].toString()) : Type::NONE;
                read_six(line[6], set.evs);
                read_six(line[7], set.ivs);
                const QJsonArray nature = natures[line[8].toString()].toArray();
                if (nature.size() == 2){
                    set.nature = Nature{(int8_t)nature[0].toInt(), (int8_t)nature[1].toInt()};
                }
                set.gigantamax = line[9].toInt() != 0;
                out[species->second].push_back(std::move(set));
            }
        }
    }
};


std::shared_ptr<const Dex> Dex::get(int table){
    static std::mutex lock;
    static std::map<int, std::shared_ptr<const Dex>> loaded;
    std::lock_guard<std::mutex> lg(lock);
    std::shared_ptr<const Dex>& kept = loaded[table];
    if (kept){
        return kept;
    }
    const QJsonObject root = read_file("dex.json");
    std::shared_ptr<Dex> dex = std::make_shared<Dex>();
    dex->m_table = table;
    const Loader loader(*dex);
    loader.load(root);
    const QJsonObject sets = read_file("sets-" + QString::number(table) + ".json");
    const QJsonObject natures = root["natures"].toObject();
    loader.load_sets(sets["random"].toObject(), natures, dex->m_random);
    loader.load_sets(sets["usual"].toObject(), natures, dex->m_usual);
    for (size_t c = 0; c < dex->m_random.size(); c++){
        if (!dex->m_random[c].empty()){
            dex->m_random_species.push_back((uint16_t)c);
        }
    }
    kept = std::move(dex);
    return kept;
}


uint16_t Dex::find_species(const std::string& name) const{
    const auto found = m_species_ids.find(to_showdown_id(name));
    return found == m_species_ids.end() || !m_species[found->second].exists ? (uint16_t)0 : found->second;
}
M Dex::find_move(const std::string& name) const{
    std::string id = to_showdown_id(name);
    auto found = m_move_ids.find(id);
    if (found == m_move_ids.end()){
        //  "hiddenpowerfire60", "return102": with the power behind it.
        while (!id.empty() && id.back() >= '0' && id.back() <= '9'){
            id.pop_back();
        }
        found = m_move_ids.find(id);
    }
    return found == m_move_ids.end() || !m_moves[found->second].exists ? M::NONE : (M)found->second;
}
I Dex::find_item(const std::string& name) const{
    const auto found = m_item_ids.find(to_showdown_id(name));
    return found == m_item_ids.end() ? I::NONE : (I)found->second;
}
A Dex::find_ability(const std::string& name) const{
    const auto found = m_ability_ids.find(to_showdown_id(name));
    return found == m_ability_ids.end() ? A::NONE : (A)found->second;
}
Type Dex::find_type(const std::string& name){
    const std::string id = to_showdown_id(name);
    for (size_t c = 0; c < TYPES; c++){
        if (!id.empty() && id == to_showdown_id(TYPE_NAMES[c])){
            return (Type)c;
        }
    }
    return Type::NONE;
}
const char* Dex::type_name(Type type){
    return TYPE_NAMES[(size_t)type];
}
Nature Dex::find_nature(const std::string& name){
    struct Entry{
        const char* id;
        Nature nature;
    };
    static const Entry NATURES[] = {
        {"adamant", {ATK, SPA}}, {"bold", {DEF, ATK}}, {"brave", {ATK, SPE}}, {"calm", {SPD, ATK}}, {"careful", {SPD, SPA}},
        {"gentle", {SPD, DEF}}, {"hasty", {SPE, DEF}}, {"impish", {DEF, SPA}}, {"jolly", {SPE, SPA}}, {"lax", {DEF, SPD}},
        {"lonely", {ATK, DEF}}, {"mild", {SPA, DEF}}, {"modest", {SPA, ATK}}, {"naive", {SPE, SPD}}, {"naughty", {ATK, SPD}},
        {"quiet", {SPA, SPE}}, {"rash", {SPA, SPD}}, {"relaxed", {DEF, SPE}}, {"sassy", {SPD, SPE}}, {"timid", {SPE, ATK}},
    };
    const std::string id = to_showdown_id(name);
    for (const Entry& entry : NATURES){
        if (id == entry.id){
            return entry.nature;
        }
    }
    return Nature();
}


const std::vector<KnownSet>& Dex::sets(uint16_t species, bool random) const{
    static const std::vector<KnownSet> NONE;
    if (species >= m_species.size()){
        return NONE;
    }
    //  A forme may be known under its species, and the other way.
    for (const uint16_t id : {species, m_species[species].base}){
        if (!random && !m_usual[id].empty()){
            return m_usual[id];
        }
        if (!m_random[id].empty()){
            return m_random[id];
        }
    }
    return NONE;
}


void Dex::stats(uint16_t species, int level, const uint8_t evs[6], const uint8_t ivs[6], Nature nature, uint16_t out[6]) const{
    const Species& data = m_species[species];
    if (gen() <= 2){
        //  DVs of 0 to 15 (twice that here), and the root of the Stat Exp.
        for (int c = 0; c < 6; c++){
            const int base = c == 0 ? data.hp : data.stats[c - 1];
            const int value = (2 * base + ivs[c] / 2 * 2 + evs[c] / 4) * level / 100;
            out[c] = (uint16_t)std::min(999, value + (c == 0 ? level + 10 : 5));
        }
        return;
    }
    out[0] = data.hp == 1 ? (uint16_t)1 : (uint16_t)((2 * data.hp + ivs[0] + evs[0] / 4 + 100) * level / 100 + 10);
    for (int c = 0; c < 5; c++){
        int value = (2 * data.stats[c] + ivs[c + 1] + evs[c + 1] / 4) * level / 100 + 5;
        if (nature.plus == c && nature.minus != c){
            value = value * 110 / 100;
        }else if (nature.minus == c && nature.plus != c){
            value = value * 90 / 100;
        }
        out[c + 1] = (uint16_t)value;
    }
}



}
}
}

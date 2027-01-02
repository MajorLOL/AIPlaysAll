/*  AIPlaysAll Collection Ways
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <functional>
#include <map>
#include <QJsonArray>
#include <QJsonDocument>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_OutbreakReader.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_CollectionWays.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Collection{


namespace{

using Slugs = std::vector<std::string>;
using Found = std::function<bool(const CollectionData&, const VersionInfo&, const std::string& slug)>;
using Options = std::function<QJsonObject(const VersionInfo&, const Slugs&)>;

Slugs words_of(const char* text){
    Slugs out;
    for (const QString& word : QString::fromUtf8(text).split(' ', Qt::SkipEmptyParts)){
        out.push_back(word.toStdString());
    }
    return out;
}
Found named(const char* text){
    return [list = words_of(text)](const CollectionData&, const VersionInfo&, const std::string& slug){
        return std::find(list.begin(), list.end(), slug) != list.end();
    };
}
//  It is in such a place without any trick ("swarm", ...).
Found in_places(const char* kinds){
    return [list = words_of(kinds)](const CollectionData&, const VersionInfo& version, const std::string& slug){
        const std::vector<Record>& records = version.records(slug);
        return std::any_of(records.begin(), records.end(), [&](const Record& record){
            return record.kind == Record::Kind::AT && record.note != "swarm" && record.note != "radar" &&
                std::find(list.begin(), list.end(), record.how) != list.end();
        });
    };
}
Options always(QJsonObject options){
    return [options = std::move(options)](const VersionInfo&, const Slugs&){
        return options;
    };
}
//  The option is the species itself.
Options by_slug(const char* key, QJsonObject more = {}){
    return [key = QString(key), more = std::move(more)](const VersionInfo&, const Slugs& slugs){
        QJsonObject options = more;
        options[key] = QString::fromStdString(slugs.front());
        return options;
    };
}
QJsonArray array_of(const Slugs& slugs){
    QJsonArray out;
    for (const std::string& slug : slugs){
        out.append(QString::fromStdString(slug));
    }
    return out;
}

//  A list of the resources; empty when they are not there.
const Slugs& resource_list(const char* path){
    static std::map<std::string, Slugs> read;
    const auto found = read.find(path);
    if (found != read.end()){
        return found->second;
    }
    Slugs list;
    try{
        list = Pokemon::load_pokemon_slug_json_list(path);
    }catch (...){
    }
    return read[path] = std::move(list);
}
const char* const LA_OUTBREAKS = "PokemonLA/OutbreakList.json";
const char* const LA_FIRST_WAVES = "PokemonLA/MMOFirstWaveSpriteList.json";
//  Those of a list that are one of "slugs", or a form of one ("qwilfish-hisuian").
Slugs forms_in(const Slugs& list, const Slugs& slugs){
    const CollectionData& data = CollectionData::instance();
    Slugs out;
    for (const std::string& form : list){
        std::string species = form;
        while (data.number(species) == 0 && species.find('-') != std::string::npos){
            species.resize(species.rfind('-'));
        }
        if (std::find(slugs.begin(), slugs.end(), species) != slugs.end()){
            out.push_back(form);
        }
    }
    return out;
}

//  {the boss as Max Lair calls it: its species}
const std::map<std::string, std::string>& max_lair_bosses(){
    static const std::map<std::string, std::string> bosses = []{
        std::map<std::string, std::string> out;
        try{
            using namespace NintendoSwitch::PokemonSwSh::MaxLairInternal;
            for (const auto& item : all_bosses_by_dex()){
                out[item.second] = get_maxlair_slugs(item.second).name_slug;
            }
        }catch (...){
            out.clear();
        }
        return out;
    }();
    return bosses;
}
QJsonObject max_lair_options(const Slugs& slugs){
    QJsonArray rows;
    for (const auto& [boss, species] : max_lair_bosses()){
        const bool wanted = std::find(slugs.begin(), slugs.end(), species) != slugs.end();
        rows.append(QJsonObject{
            {"slug", QString::fromStdString(boss)},
            {"Action", wanted ? "always-stop" : "stop-if-shiny"},
        });
    }
    return {{"BOSS_LIST", rows}};
}

//  The Auto Story of FireRed and LeafGreen registers it, with one of the starters.
bool in_frlg_story(const VersionInfo& version, const std::string& slug){
    size_t count = 0;
    const auto* list = NintendoSwitch::PokemonFRLG::AutoStoryDex::collection(count);
    const int bits = version.id == "leafgreen" ? 0x38 : 0x07;
    for (size_t c = 0; c < count; c++){
        if (slug == list[c].slug){
            return (list[c].available & bits) != 0;
        }
    }
    return false;
}


//  What a program does for which Pokemon. The first one that fits is the best.
struct Rule{
    std::string game;
    std::string version;        //  empty: all of them
    Way::Kind kind;
    std::string program;        //  after "PokemonFRLG:"
    Found found;
    Options options;
    bool many = false;
};

const std::vector<Rule>& rules(){
    using Kind = Way::Kind;
    static const QJsonObject NONE;
    static const std::vector<Rule> TABLE{
        //  ---- FireRed and LeafGreen
        //  (Its last chapter catches what its table still misses.)
        {"PokemonFRLG", "", Kind::CATCH, "AutoStory",
            [](const CollectionData&, const VersionInfo& version, const std::string& slug){ return in_frlg_story(version, slug); },
            [](const VersionInfo& version, const Slugs&){ return QJsonObject{{"GAME_VERSION", QString::fromStdString(version.id)}}; }, true},
        {"PokemonFRLG", "", Kind::SHINY, "LegendaryReset", named("articuno zapdos moltres mewtwo deoxys lugia electrode"), always({{"TARGET", "press_a"}})},
        {"PokemonFRLG", "", Kind::SHINY, "LegendaryReset", named("ho-oh"), always({{"TARGET", "walk_up"}})},
        {"PokemonFRLG", "", Kind::SHINY, "LegendaryReset", named("snorlax"), always({{"TARGET", "snorlax"}})},
        {"PokemonFRLG", "", Kind::SHINY, "GiftReset", named("bulbasaur charmander squirtle"), always({{"TARGET", "starters"}})},
        {"PokemonFRLG", "", Kind::SHINY, "GiftReset", named("hitmonlee hitmonchan magikarp"), always({{"TARGET", "hitmon"}})},
        {"PokemonFRLG", "", Kind::SHINY, "GiftReset", named("eevee"), always({{"TARGET", "eevee"}})},
        {"PokemonFRLG", "", Kind::SHINY, "GiftReset", named("lapras"), always({{"TARGET", "lapras"}})},
        {"PokemonFRLG", "", Kind::SHINY, "GiftReset", named("omanyte kabuto aerodactyl"), always({{"TARGET", "fossils"}})},
        {"PokemonFRLG", "", Kind::SHINY, "PrizeCornerReset", named("abra"), always({{"SLOT", "slot0"}})},
        {"PokemonFRLG", "", Kind::SHINY, "PrizeCornerReset", named("clefairy"), always({{"SLOT", "slot1"}})},
        {"PokemonFRLG", "firered", Kind::SHINY, "PrizeCornerReset", named("dratini"), always({{"SLOT", "slot2"}})},
        {"PokemonFRLG", "leafgreen", Kind::SHINY, "PrizeCornerReset", named("pinsir"), always({{"SLOT", "slot2"}})},
        {"PokemonFRLG", "firered", Kind::SHINY, "PrizeCornerReset", named("scyther"), always({{"SLOT", "slot3"}})},
        {"PokemonFRLG", "leafgreen", Kind::SHINY, "PrizeCornerReset", named("dratini"), always({{"SLOT", "slot3"}})},
        {"PokemonFRLG", "", Kind::SHINY, "PrizeCornerReset", named("porygon"), always({{"SLOT", "slot4"}})},
        {"PokemonFRLG", "", Kind::SHINY, "ShinyHuntRockSmash", named("slugma magcargo"), always({{"PLACE", "ruby-path-b3f"}})},
        {"PokemonFRLG", "", Kind::SHINY, "ShinyHuntSweetScent", in_places("wild"), always(NONE)},
        {"PokemonFRLG", "", Kind::SHINY, "ShinyHuntFishing", in_places("fish"), always(NONE)},

        //  ---- Ruby, Sapphire and Emerald
        {"PokemonRSE", "", Kind::CATCH, "CatchRng", named("regirock regice registeel kecleon voltorb electrode"), by_slug("TARGET")},
        {"PokemonRSE", "emerald", Kind::CATCH, "CatchRng", named("lugia ho-oh deoxys"), by_slug("TARGET")},
        {"PokemonRSE", "emerald", Kind::CATCH, "CatchRng", named("rayquaza"), always({{"TARGET", "rayquaza-e"}})},
        {"PokemonRSE", "ruby", Kind::CATCH, "CatchRng", named("rayquaza"), always({{"TARGET", "rayquaza-rs"}})},
        {"PokemonRSE", "sapphire", Kind::CATCH, "CatchRng", named("rayquaza"), always({{"TARGET", "rayquaza-rs"}})},
        {"PokemonRSE", "emerald", Kind::CATCH, "CatchRng", named("groudon"), always({{"TARGET", "groudon-e"}})},
        {"PokemonRSE", "emerald", Kind::CATCH, "CatchRng", named("kyogre"), always({{"TARGET", "kyogre-e"}})},
        {"PokemonRSE", "ruby", Kind::CATCH, "CatchRng", named("groudon"), always({{"TARGET", "groudon-r"}})},
        {"PokemonRSE", "sapphire", Kind::CATCH, "CatchRng", named("kyogre"), always({{"TARGET", "kyogre-s"}})},
        {"PokemonRSE", "ruby", Kind::SHINY, "RoamerReset", named("latios"), always({{"TARGET", "ruby-latios"}})},
        {"PokemonRSE", "sapphire", Kind::SHINY, "RoamerReset", named("latias"), always({{"TARGET", "sapphire-latias"}})},
        {"PokemonRSE", "emerald", Kind::SHINY, "RoamerReset", named("latias"), always({{"TARGET", "emerald-latias"}})},
        {"PokemonRSE", "emerald", Kind::SHINY, "RoamerReset", named("latios"), always({{"TARGET", "emerald-latios"}})},
        {"PokemonRSE", "ruby", Kind::SHINY, "AudioStarterReset", named("treecko torchic mudkip"), by_slug("TARGET")},
        {"PokemonRSE", "sapphire", Kind::SHINY, "AudioStarterReset", named("treecko torchic mudkip"), by_slug("TARGET")},
        {"PokemonRSE", "", Kind::SHINY, "GiftReset", named("lileep anorith"), always({{"TARGET", "fossils"}})},
        {"PokemonRSE", "", Kind::SHINY, "GiftReset", named("castform beldum"), by_slug("TARGET")},
        {"PokemonRSE", "", Kind::SHINY, "ShinyHuntRockSmash", named("nosepass"), always({{"PLACE", "granite-cave"}})},
        {"PokemonRSE", "", Kind::SHINY, "ShinyHuntWild", in_places("wild"), always({{"METHOD", "spin-lr"}})},
        {"PokemonRSE", "", Kind::SHINY, "ShinyHuntWild", in_places("fish"), always({{"METHOD", "fishing"}})},

        //  ---- Let's Go
        {"PokemonLGPE", "", Kind::SHINY, "GiftReset", named("persian arcanine"), always({{"EXTRA_DIALOG", true}})},
        {"PokemonLGPE", "", Kind::SHINY, "GiftReset", named("bulbasaur charmander squirtle hitmonlee hitmonchan porygon lapras"), always({{"EXTRA_DIALOG", false}})},
        {"PokemonLGPE", "", Kind::SHINY, "LegendaryReset", named("mewtwo articuno zapdos moltres"), always({{"TARGET", "mewtwo"}})},
        {"PokemonLGPE", "", Kind::SHINY, "LegendaryReset", named("snorlax electrode"), by_slug("TARGET")},
        {"PokemonLGPE", "", Kind::SHINY, "FossilRevival", named("omanyte kabuto aerodactyl"), always(NONE)},

        //  ---- Sword and Shield
        {"PokemonSwSh", "", Kind::CATCH, "MaxLair-BossFinder",
            [](const CollectionData&, const VersionInfo&, const std::string& slug){
                const std::map<std::string, std::string>& bosses = max_lair_bosses();
                return std::any_of(bosses.begin(), bosses.end(), [&](const auto& item){ return item.second == slug; });
            },
            [](const VersionInfo&, const Slugs& slugs){ return max_lair_options(slugs); }, true},
        {"PokemonSwSh", "", Kind::CATCH, "StatsReset", named("type-null cosmog poipole kubfu"), by_slug("POKEMON")},
        {"PokemonSwSh", "", Kind::CATCH, "StatsResetRegi", named("regirock regice registeel regieleki regidrago"), always(NONE)},
        {"PokemonSwSh", "", Kind::CATCH, "StatsResetOverworld", named("keldeo cobalion terrakion virizion"), by_slug("TARGET")},
        {"PokemonSwSh", "", Kind::CATCH, "StatsResetCalyrex", named("calyrex glastrier spectrier"), always(NONE)},
        {"PokemonSwSh", "", Kind::CATCH, "MultiGameFossil", named("dracozolt arctozolt dracovish arctovish"), always(NONE)},
        {"PokemonSwSh", "", Kind::FIND, "DexRecFinder",
            [](const CollectionData& data, const VersionInfo& version, const std::string& slug){
                const Slugs& list = resource_list("PokemonSwSh/Pokedex-Combined.json");
                return std::find(list.begin(), list.end(), slug) != list.end() && in_places("wild water fish")(data, version, slug);
            },
            [](const VersionInfo&, const Slugs& slugs){
                return QJsonObject{{"FILTERS", QJsonObject{{"Enabled", true}, {"DESIRED", QString::fromStdString(slugs.front())}}}};
            }},

        //  ---- Brilliant Diamond and Shining Pearl
        {"PokemonBDSP", "", Kind::FIND, "RoamerHunt", named("mesprit cresselia"), by_slug("ROAMER", {{"NOT_SHINY", "stop"}})},
        {"PokemonBDSP", "", Kind::SHINY, "StarterReset", named("turtwig chimchar piplup"), by_slug("STARTER")},
        {"PokemonBDSP", "", Kind::SHINY, "LegendaryReset",
            named("dialga palkia giratina azelf uxie heatran regigigas articuno zapdos moltres mewtwo raikou entei suicune lugia ho-oh "
                "regirock regice registeel latias latios kyogre groudon rayquaza"), always(NONE)},
        {"PokemonBDSP", "", Kind::SHINY, "FossilReset", named("cranidos shieldon omanyte kabuto aerodactyl lileep anorith"), always(NONE)},
        {"PokemonBDSP", "", Kind::SHINY, "PokeRadarChain", in_places("wild"), by_slug("CHOSEN_SPECIES", {{"SPECIES", "chosen"}, {"BATTLE", "catch"}})},
        {"PokemonBDSP", "", Kind::SHINY, "ShinyHuntFishing", in_places("fish"), always(NONE)},

        //  ---- Legends: Arceus
        {"PokemonLA", "", Kind::FIND, "UnownFinder", named("unown"), always(NONE)},
        {"PokemonLA", "", Kind::FIND, "OutbreakFinder",
            [](const CollectionData&, const VersionInfo&, const std::string& slug){
                return !forms_in(resource_list(LA_OUTBREAKS), {slug}).empty() || !forms_in(resource_list(LA_FIRST_WAVES), {slug}).empty();
            },
            [](const VersionInfo&, const Slugs& slugs){
                return QJsonObject{
                    {"DESIRED_MO_SLUGS", array_of(forms_in(resource_list(LA_OUTBREAKS), slugs))},
                    {"DESIRED_MMO_SLUGS", array_of(forms_in(resource_list(LA_FIRST_WAVES), slugs))},
                };
            }, true},
        {"PokemonLA", "", Kind::SHINY, "EnamorusReset", named("enamorus"), always(NONE)},

        //  ---- Scarlet and Violet
        {"PokemonSV", "", Kind::CATCH, "StatsResetStarter", named("sprigatito fuecoco quaxly"), by_slug("STARTER")},
        {"PokemonSV", "", Kind::CATCH, "StatsReset", named("wo-chien chien-pao ting-lu chi-yu"), always({{"TARGET", "treasures-of-ruin"}})},
        {"PokemonSV", "", Kind::CATCH, "StatsReset", named("okidogi munkidori fezandipiti"), always({{"TARGET", "loyal-three"}})},
        {"PokemonSV", "", Kind::CATCH, "StatsResetEventBattle", named("pecharunt"), by_slug("TARGET")},
        //  (On the map a species that the Pokedex does not have yet is a question mark.)
        {"PokemonSV", "", Kind::FIND, "OutbreakFinder",
            [](const CollectionData& data, const VersionInfo& version, const std::string& slug){
                const Slugs& list = NintendoSwitch::PokemonSV::OUTBREAK_SPECIES();
                return std::find(list.begin(), list.end(), slug) != list.end() && in_places("here")(data, version, slug);
            },
            [](const VersionInfo&, const Slugs& slugs){
                return QJsonObject{{"SPECIES", array_of(slugs)}, {"UNKNOWN_OUTBREAKS", true}};
            }, true},

        //  ---- Legends: Z-A
        {"PokemonLZA", "", Kind::FIND, "NewSpeciesFinder",
            [](const CollectionData& data, const VersionInfo& version, const std::string& slug){
                const int number = data.number(slug);
                //  (The fossils are revived, and the legendary ones wait in places of their own.)
                const bool special = number == 142 || (number >= 696 && number <= 699) || named("latias latios cobalion terrakion virizion")(data, version, slug);
                return !special && in_places("here")(data, version, slug);
            },
            [](const VersionInfo& version, const Slugs& slugs){
                const Slugs& city = version.lists.front().slugs;
                const bool here = std::find(city.begin(), city.end(), slugs.front()) != city.end();
                return QJsonObject{{"PLACE", here ? "wild-zone" : "hyperspace"}};
            }, true},
        {"PokemonLZA", "", Kind::SHINY, "ShinyHunt-HyperspaceLegendary", named("latias latios cobalion terrakion virizion"), by_slug("LEGENDARY")},
        {"PokemonLZA", "", Kind::SHINY, "AutoFossil", named("aerodactyl tyrunt amaura"), always(NONE)},
    };
    return TABLE;
}

//  The program with which an AI plays a game; empty: none does.
std::string ai_program(const std::string& game){
    static const std::map<std::string, std::string> OTHER{
        {"PokemonDS", "AIPlaysAll:DSClaudePlays"},
        {"PokemonXY", "AIPlaysAll:3DSClaudePlays"},
        {"PokemonUSUM", "AIPlaysAll:3DSClaudePlays"},
        {HOME_KEY, ""},
    };
    const auto found = OTHER.find(game);
    return found == OTHER.end() ? game + ":ClaudePlays" : found->second;
}

//  What the AI is asked. In English: that is what its rules are in.
QString ai_goal(const GameInfo& game, const VersionInfo& version, const std::string& slug){
    const QString name = species_name(slug);
    QStringList lines{QString("Get a %1 in Pokemon %2.").arg(name, QString::fromStdString(version.name))};
    for (const Record& record : version.records(slug)){
        const QString from = record.from.empty() ? QString() : species_name(record.from);
        const QString place = QString::fromStdString(record.place);
        if (record.kind == Record::Kind::AT && record.how != "here" && record.how != "event"){
            static const std::map<std::string, QString> HOW{
                {"wild", "in the wild"}, {"water", "on the water (Surf)"}, {"fish", "with a fishing rod"}, {"tree", "in a tree"},
                {"rock", "under rocks (Rock Smash)"}, {"gift", "as a gift"}, {"static", "standing in one place"}, {"raid", "in a raid"},
                {"snag", "as a Shadow Pokemon of a trainer"}, {"npc", "in a trade with someone in the game"},
                {"adventure", "in a Dynamax Adventure"}, {"roams", "roaming from route to route"},
            };
            QString line = "It can be had " + HOW.at(record.how);
            if (!place.isEmpty()){
                line += ", at " + place;
            }
            if (record.chance > 0 && record.chance < 100 && record.how != "gift" && record.how != "static"){
                line += QString(" (about %1% of the Pokemon there)").arg(record.chance);
            }
            if (!record.note.empty()){
                static const std::map<std::string, QString> WHEN{
                    {"swarm", "during a swarm"}, {"radar", "with the Poke Radar"}, {"radio", "with the radio on"},
                    {"morning", "in the morning"}, {"day", "by day"}, {"night", "by night"},
                };
                line += ", " + WHEN.at(record.note);
            }
            lines.append(line + ".");
        }else if (record.kind == Record::Kind::EVOLVE && record.how != "trade" && record.how != "trade-item"){
            QString line = QString("A %1 evolves into it").arg(from);
            if (record.how == "level"){
                line += QString(" at level %1").arg(record.level);
            }else if (record.how == "item"){
                line += QString(" with a %1").arg(QString::fromStdString(record.item));
            }else if (record.how == "hold"){
                line += QString(" when it levels up while it holds a %1").arg(QString::fromStdString(record.item));
            }else if (record.how == "friendship"){
                line += " when it levels up and likes its trainer";
            }
            lines.append(line + ".");
        }else if (record.kind == Record::Kind::BREED){
            lines.append(QString("It hatches from the Egg of a %1.").arg(from));
        }
    }
    lines.append("Do not release or trade any Pokemon for it. It is done when the " + name + " is in the party or in a box and the game is saved.");
    (void)game;
    return lines.join(' ');
}

//  Another one of its group was taken: this save does not get it any more.
bool other_was_taken(const CollectionData& data, const VersionInfo& version, const std::set<std::string>& owned, const std::string& slug){
    auto has_one_of = [&](const std::set<std::string>& line){
        return std::any_of(line.begin(), line.end(), [&](const std::string& one){ return owned.count(one) != 0; });
    };
    for (const std::vector<std::string>& group : version.one_of){
        bool mine = false;
        bool other = false;
        for (const std::string& first : group){
            const std::set<std::string> line = data.line_of(first);
            if (line.count(slug) != 0){
                mine = true;
                if (has_one_of(line)){
                    return false;
                }
            }else if (has_one_of(line)){
                other = true;
            }
        }
        if (mine && other){
            return true;
        }
    }
    return false;
}

Way simple(Way::Kind kind, std::string from = {}, std::string item = {}){
    Way way;
    way.kind = kind;
    way.from = std::move(from);
    way.item = std::move(item);
    return way;
}

}


std::vector<Way> ways_to(const CollectionData& data, const Player& player, const std::string& slug){
    using Kind = Way::Kind;
    const GameInfo* game = data.game(player.game);
    const VersionInfo* version = game == nullptr ? nullptr : game->version(player.version);
    if (version == nullptr && game != nullptr && !game->versions.empty()){
        version = &game->versions.front();
    }
    if (version == nullptr){
        return {simple(Kind::OTHER_GAME)};
    }
    const std::vector<Record>& records = version->records(slug);
    if (!version->obtainable(slug)){
        if (records.empty()){
            return {simple(Kind::OTHER_GAME)};
        }
        const Record& record = records.front();
        return {record.kind == Record::Kind::VERSION ? simple(Kind::OTHER_VERSION, record.from) : simple(Kind::EVENT)};
    }
    if (other_was_taken(data, *version, player.owned, slug)){
        return {simple(Kind::CHOICE)};
    }

    std::vector<Way> programs;
    std::vector<Way> shiny;
    for (const Rule& rule : rules()){
        if (rule.game != game->key || (!rule.version.empty() && rule.version != version->id) || !rule.found(data, *version, slug)){
            continue;
        }
        Way way;
        way.kind = rule.kind;
        way.program = rule.game + ":" + rule.program;
        way.options = rule.options(*version, {slug});
        way.many = rule.many;
        (rule.kind == Kind::SHINY ? shiny : programs).push_back(std::move(way));
    }

    std::vector<Way> ready;         //  what it comes out of is there
    std::vector<Way> later;
    bool by_hand = false;           //  an AI can do it: no trade is needed
    for (const Record& record : records){
        if (record.kind == Record::Kind::AT && record.how != "event"){
            by_hand = true;
        }else if (record.kind == Record::Kind::BREED){
            by_hand = true;
            (player.owned.count(record.from) != 0 ? ready : later).push_back(simple(Kind::BREED, record.from));
        }else if (record.kind == Record::Kind::EVOLVE){
            const bool trade = record.how == "trade" || record.how == "trade-item";
            by_hand |= !trade;
            Way way = simple(trade ? Kind::TRADE : Kind::EVOLVE, record.from, trade ? record.item : std::string());
            if (record.how == "level" && game->key == "PokemonRSE"){
                way.program = "PokemonRSE:LevelTrainer";
                way.options = QJsonObject{{"GAME", QString::fromStdString(version->id)}, {"LEVEL", record.level}};
            }else if (record.how == "level" && game->key == "PokemonSV"){
                way.program = "PokemonSV:MassEvolve";
                way.options = QJsonObject{{"WHO", "party"}};
            }
            (player.owned.count(record.from) != 0 ? ready : later).push_back(std::move(way));
        }
    }

    std::vector<Way> out = std::move(programs);
    out.insert(out.end(), ready.begin(), ready.end());
    const std::string ai = ai_program(game->key);
    if (by_hand && !ai.empty()){
        Way way;
        way.kind = Kind::AI;
        way.program = ai;
        way.options = QJsonObject{{"GOAL", ai_goal(*game, *version, slug)}};
        out.push_back(std::move(way));
    }
    out.insert(out.end(), later.begin(), later.end());
    out.insert(out.end(), shiny.begin(), shiny.end());
    if (out.empty()){
        out.push_back(simple(Kind::IN_GAME));
    }
    return out;
}

namespace{
//  So many more names go in the goal of an AI: it can look up where they are.
constexpr size_t MOST_FOR_AI = 20;
}

std::vector<Step> plan(const CollectionData& data, const Player& player){
    const GameInfo* game = data.game(player.game);
    const VersionInfo* version = game == nullptr ? nullptr : game->version(player.version);
    std::vector<Step> steps;
    if (version == nullptr){
        return steps;
    }
    for (const std::string& slug : version->slugs()){
        if (player.owned.count(slug) != 0){
            continue;
        }
        const Way way = ways_to(data, player, slug).front();
        auto step = std::find_if(steps.begin(), steps.end(), [&](const Step& one){
            return one.way.kind == way.kind && one.way.program == way.program;
        });
        if (step == steps.end()){
            steps.push_back({way, {}});
            step = steps.end() - 1;
        }
        step->slugs.push_back(slug);
    }
    for (Step& step : steps){
        if (step.way.kind == Way::Kind::AI && step.slugs.size() > 1){
            //  It gets the first one, and then goes on with the next ones.
            QStringList more;
            for (size_t c = 1; c < step.slugs.size() && c <= MOST_FOR_AI; c++){
                more.append(species_name(step.slugs[c]));
            }
            step.way.options["GOAL"] = step.way.options.value("GOAL").toString() + " After that, get one of each of these too, the nearest first: " + more.join(", ") + ".";
        }
        if (!step.way.many){
            continue;
        }
        for (const Rule& rule : rules()){
            if (rule.kind == step.way.kind && rule.game + ":" + rule.program == step.way.program){
                step.way.options = rule.options(*version, step.slugs);
                break;
            }
        }
    }
    std::stable_sort(steps.begin(), steps.end(), [](const Step& a, const Step& b){
        return a.way.kind != b.way.kind ? a.way.kind < b.way.kind : a.slugs.size() > b.slugs.size();
    });
    return steps;
}

namespace{
//  The row of a table that is for this Pokemon; nullptr when there is none.
JsonObject* row_of(JsonArray& rows, const std::string& slug){
    for (JsonValue& row : rows){
        JsonObject* object = row.to_object();
        const std::string* name = object == nullptr ? nullptr : object->get_string("slug");
        if (name != nullptr && *name == slug){
            return object;
        }
    }
    return nullptr;
}
}

void merge_options(JsonObject& settings, const QJsonObject& options){
    for (auto iter = options.begin(); iter != options.end(); ++iter){
        JsonValue& place = settings[iter.key().toStdString()];
        if (iter.value().isObject()){
            if (place.to_object() == nullptr){
                place = JsonObject();
            }
            merge_options(*place.to_object(), iter.value().toObject());
            continue;
        }
        //  A table with a fixed row for each Pokemon: the other columns of a row stay as they are.
        const QJsonArray table = iter.value().toArray();
        JsonArray* rows = place.to_array();
        if (rows != nullptr && !table.isEmpty() && std::all_of(table.begin(), table.end(), [&](const QJsonValue& row){
            const std::string slug = row.toObject().value("slug").toString().toStdString();
            return !slug.empty() && row_of(*rows, slug) != nullptr;
        })){
            for (const QJsonValue& row : table){
                merge_options(*row_of(*rows, row.toObject().value("slug").toString().toStdString()), row.toObject());
            }
            continue;
        }
        //  (As a list of one: a document has no bare values.)
        const QByteArray text = QJsonDocument(QJsonArray{iter.value()}).toJson(QJsonDocument::Compact);
        place = parse_json(text.mid(1, text.size() - 2).toStdString());
    }
}


//  ---------------------------------------------------------------------
//  In words
//  ---------------------------------------------------------------------

QString way_title(const Way& way, const QString& program){
    using Kind = Way::Kind;
    switch (way.kind){
    case Kind::CATCH:           return tr_ui("Catch with %1").arg(program);
    case Kind::FIND:            return tr_ui("Find with %1").arg(program);
    case Kind::AI:              return tr_ui("Let an AI catch it");
    case Kind::EVOLVE:          return way.program.empty() ? tr_ui("Evolve") : tr_ui("Evolve with %1").arg(program);
    case Kind::TRADE:           return tr_ui("Trade, so that it evolves");
    case Kind::BREED:           return tr_ui("Hatch from an Egg");
    case Kind::SHINY:           return tr_ui("Hunt a shiny with %1").arg(program);
    case Kind::IN_GAME:         return tr_ui("Catch it yourself");
    case Kind::CHOICE:          return tr_ui("You chose another one");
    case Kind::OTHER_VERSION:   return tr_ui("Only in the other version");
    case Kind::OTHER_GAME:      return tr_ui("From another game");
    case Kind::EVENT:           return tr_ui("Only from an event");
    }
    return QString();
}

QString way_words(const CollectionData& data, const Way& way){
    using Kind = Way::Kind;
    const QString from = way.from.empty() ? QString() : species_name(way.from);
    switch (way.kind){
    case Kind::CATCH:           return tr_ui("The program catches it. Its options are filled in; read there where the player has to stand.");
    case Kind::FIND:            return tr_ui("The program finds it and stops. You catch it.");
    case Kind::AI:              return tr_ui("The AI gets the goal and the places. It needs the key of an AI.");
    case Kind::EVOLVE:          return tr_ui("It evolves from %1.").arg(from);
    case Kind::TRADE:
        return way.item.empty() ? tr_ui("%1 evolves when it is traded.").arg(from)
            : tr_ui("%1 evolves when it is traded while it holds: %2.").arg(from, QString::fromStdString(way.item));
    case Kind::BREED:           return tr_ui("It hatches from the Egg of %1.").arg(from);
    case Kind::SHINY:           return tr_ui("This goes on until it is shiny, which can take days.");
    case Kind::IN_GAME:         return tr_ui("It is in this game. No program catches it yet.");
    case Kind::CHOICE:          return tr_ui("A save gets only one of them. Trade for it, or start a new game.");
    case Kind::OTHER_VERSION:
        for (const GameInfo& game : data.games()){
            if (const VersionInfo* version = game.version(way.from); version != nullptr){
                return tr_ui("Only %1 has it. Trade for it.").arg(QString::fromStdString(version->name));
            }
        }
        return QString();
    case Kind::OTHER_GAME:      return tr_ui("It is not in this game. Move it from another one.");
    case Kind::EVENT:           return tr_ui("It was given away at an event.");
    }
    return QString();
}

QString record_words(const GameInfo& game, const Record& record){
    const QString from = record.from.empty() ? QString() : species_name(record.from);
    const QString item = QString::fromStdString(record.item);
    switch (record.kind){
    case Record::Kind::BREED:
        return tr_ui("Hatches from the Egg of %1").arg(from);
    case Record::Kind::VERSION:
        return tr_ui("Only in %1").arg(version_name(game, record.from));
    case Record::Kind::EVOLVE:
        if (record.how == "level"){
            return tr_ui("Evolves from %1 at level %2").arg(from).arg(record.level);
        }else if (record.how == "item"){
            return tr_ui("Evolves from %1 with: %2").arg(from, item);
        }else if (record.how == "hold"){
            return tr_ui("Evolves from %1 while it holds: %2").arg(from, item);
        }else if (record.how == "trade"){
            return tr_ui("Evolves from %1 in a trade").arg(from);
        }else if (record.how == "trade-item"){
            return tr_ui("Evolves from %1 in a trade, holding: %2").arg(from, item);
        }else if (record.how == "friendship"){
            return tr_ui("Evolves from %1 when it likes you").arg(from);
        }
        return tr_ui("Evolves from %1 in a special way").arg(from);
    case Record::Kind::AT:
        break;
    }
    QString words =
        record.how == "wild" ? tr_ui("In the wild") :
        record.how == "water" ? tr_ui("On the water") :
        record.how == "fish" ? tr_ui("Fishing") :
        record.how == "tree" ? tr_ui("In a tree") :
        record.how == "rock" ? tr_ui("Under rocks") :
        record.how == "gift" ? tr_ui("As a gift") :
        record.how == "static" ? tr_ui("Waits for you") :
        record.how == "raid" ? tr_ui("In a raid") :
        record.how == "snag" ? tr_ui("A Shadow Pokémon of a trainer") :
        record.how == "npc" ? tr_ui("A trade with someone in the game") :
        record.how == "adventure" ? tr_ui("In a Dynamax Adventure") :
        record.how == "roams" ? tr_ui("Roams from place to place") :
        record.how == "event" ? tr_ui("Only from an event") : tr_ui("It is in this game");
    if (!record.place.empty()){
        words += ": " + QString::fromStdString(record.place);
    }
    QStringList more;
    if (record.chance > 0 && record.chance < 100 && record.how != "gift" && record.how != "static" && record.how != "npc" && record.how != "roams"){
        more.append(QString("%1%").arg(record.chance));
    }
    if (!record.note.empty()){
        more.append(
            record.note == "swarm" ? tr_ui("in a swarm") :
            record.note == "radar" ? tr_ui("with the Poké Radar") :
            record.note == "radio" ? tr_ui("with the radio on") :
            record.note == "morning" ? tr_ui("in the morning") :
            record.note == "day" ? tr_ui("by day") : tr_ui("by night")
        );
    }
    return more.isEmpty() ? words : words + " (" + more.join(", ") + ")";
}

std::vector<std::pair<std::string, std::vector<QJsonObject>>> all_fillings(const CollectionData& data){
    std::map<std::string, std::vector<QJsonObject>> found;
    for (const GameInfo& game : data.games()){
        for (const VersionInfo& version : game.versions){
            auto add = [&](const Way& way){
                if (way.program.empty()){
                    return;
                }
                std::vector<QJsonObject>& known = found[way.program];
                //  (The goals of an AI are all the same kind of text.)
                if ((way.kind != Way::Kind::AI || known.empty()) && std::find(known.begin(), known.end(), way.options) == known.end()){
                    known.push_back(way.options);
                }
            };
            const Player player{game.key, version.id, {}};
            for (const std::string& slug : version.slugs()){
                for (const Way& way : ways_to(data, player, slug)){
                    add(way);
                }
            }
            for (const Step& step : plan(data, player)){
                add(step.way);
            }
        }
    }
    return {found.begin(), found.end()};
}

std::vector<std::pair<const GameInfo*, const VersionInfo*>> other_games(const CollectionData& data, const std::string& game, const std::string& slug){
    std::vector<std::pair<const GameInfo*, const VersionInfo*>> out;
    for (const GameInfo& one : data.games()){
        for (const VersionInfo& version : one.versions){
            if (one.key != game && version.obtainable(slug)){
                out.emplace_back(&one, &version);
            }
        }
    }
    return out;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_CollectionWays : public UnitTest{
public:
    Test_CollectionWays()
        : UnitTest("AIPlaysAll::CollectionWays")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        (void)logger;
        (void)scope;
        using Kind = Way::Kind;
        const CollectionData& data = CollectionData::instance();
        auto first = [&](const char* game, const char* version, std::set<std::string> owned, const char* slug){
            return ways_to(data, Player{game, version, std::move(owned)}, slug).front();
        };

        Way way = first("PokemonFRLG", "leafgreen", {}, "pidgey");
        if (way.kind != Kind::CATCH || way.program != "PokemonFRLG:AutoStory" || way.options.value("GAME_VERSION") != "leafgreen"){
            return "Pidgey is not for the Auto Story of LeafGreen.";
        }
        way = first("PokemonFRLG", "firered", {"kadabra"}, "alakazam");
        if (way.kind != Kind::TRADE || way.from != "kadabra"){
            return "Alakazam does not come out of a trade.";
        }
        if (first("PokemonFRLG", "firered", {}, "sandshrew").from != "leafgreen" || first("PokemonFRLG", "firered", {}, "mew").kind != Kind::EVENT){
            return "Sandshrew or Mew can be caught in FireRed.";
        }
        if (first("PokemonFRLG", "firered", {"ivysaur"}, "charizard").kind != Kind::CHOICE ||
            first("PokemonFRLG", "firered", {"ivysaur"}, "venusaur").kind != Kind::CATCH ||
            first("PokemonFRLG", "firered", {"ivysaur", "charmander"}, "charizard").kind != Kind::CATCH
        ){
            return "The choice of the starter does not count.";
        }
        if (first(HOME_KEY, "home", {}, "sprigatito").kind != Kind::OTHER_GAME || other_games(data, HOME_KEY, "sprigatito").size() != 2){
            return "HOME does not say where Sprigatito comes from.";
        }
        way = first("PokemonRSE", "emerald", {"treecko"}, "grovyle");
        if (way.kind != Kind::EVOLVE || way.options.value("LEVEL").toInt() != 16 || way.options.value("GAME") != "emerald"){
            return "Grovyle is not trained for.";
        }
        way = first("PokemonUSUM", "ultra-sun", {}, "pikipek");
        if (way.kind != Kind::AI || !way.options.value("GOAL").toString().contains("Pikipek")){
            return "No AI is asked for Pikipek.";
        }
        if (first("PokemonSV", "scarlet", {"kadabra"}, "nothing-of-this").kind != Kind::OTHER_GAME || ways_to(data, Player{"Chess", "", {}}, "abra").empty()){
            return "What is not there has another way.";
        }

        //  A plan: everything that is missing, each once, what a program can do first.
        for (const GameInfo& game : data.games()){
            for (const VersionInfo& version : game.versions){
                const Slugs all = version.slugs();
                Player player{game.key, version.id, {all.front(), all.back()}};
                std::set<std::string> seen;
                const std::vector<Step> steps = plan(data, player);
                for (size_t c = 0; c < steps.size(); c++){
                    for (const std::string& slug : steps[c].slugs){
                        if (!seen.insert(slug).second || player.owned.count(slug) != 0){
                            return version.id + ": twice in the plan, or had already: " + slug;
                        }
                    }
                    if (c > 0 && steps[c].way.kind < steps[c - 1].way.kind){
                        return version.id + ": the plan is out of order.";
                    }
                    if (way_title(steps[c].way, "X").isEmpty() || way_words(data, steps[c].way).isEmpty()){
                        return version.id + ": a step without words.";
                    }
                }
                if (seen.size() + player.owned.size() != std::set<std::string>(all.begin(), all.end()).size()){
                    return version.id + ": the plan forgets " + std::to_string(all.size() - seen.size() - player.owned.size()) + " of them.";
                }
                for (const std::string& slug : all){
                    for (const Record& record : version.records(slug)){
                        if (record_words(game, record).isEmpty()){
                            return version.id + ": no words for " + slug;
                        }
                    }
                }
            }
        }
        const std::vector<Step> sword = plan(data, Player{"PokemonSwSh", "sword", {"mewtwo"}});
        if (sword.empty() || sword.front().way.program != "PokemonSwSh:MaxLair-BossFinder"){
            return "The legendaries of Sword do not come from Max Lair.";
        }
        size_t wanted = 0;
        for (const QJsonValue& row : sword.front().way.options.value("BOSS_LIST").toArray()){
            const QJsonObject object = row.toObject();
            const bool stops = object.value("Action") == "always-stop";
            wanted += stops ? 1 : 0;
            if (stops && object.value("slug") == "mewtwo"){
                return "Max Lair still stops at the Mewtwo that is there.";
            }
        }
        if (wanted < 30){
            return "Max Lair stops at " + std::to_string(wanted) + " bosses only.";
        }

        //  The options go between what was there.
        JsonObject settings;
        settings["KEEP"] = 3;
        settings["SUB"] = JsonObject();
        (*settings["SUB"].to_object())["OLD"] = true;
        merge_options(settings, QJsonObject{{"GOAL", "a \"b\""}, {"SUB", QJsonObject{{"NEW", QJsonArray{"x", "y"}}}}, {"LEVEL", 16}});
        if (settings.dump(0) != JsonValue(parse_json(
            "{\"KEEP\":3,\"SUB\":{\"OLD\":true,\"NEW\":[\"x\",\"y\"]},\"GOAL\":\"a \\\"b\\\"\",\"LEVEL\":16}"
        )).to_object_throw().dump(0)){
            return "The options are not merged: " + settings.dump(0);
        }
        //  A table keeps its other columns, and the order of its rows.
        JsonObject table = parse_json("{\"LIST\":[{\"slug\":\"b\",\"Do\":\"no\",\"Ball\":\"ultra\"},{\"slug\":\"a\",\"Do\":\"yes\"}]}").to_object_throw().clone();
        merge_options(table, QJsonObject{{"LIST", QJsonArray{
            QJsonObject{{"slug", "a"}, {"Do", "no"}}, QJsonObject{{"slug", "b"}, {"Do", "yes"}}
        }}});
        if (table.dump(0) != JsonValue(parse_json(
            "{\"LIST\":[{\"slug\":\"b\",\"Do\":\"yes\",\"Ball\":\"ultra\"},{\"slug\":\"a\",\"Do\":\"no\"}]}"
        )).to_object_throw().dump(0)){
            return "The rows of a table are not merged: " + table.dump(0);
        }
        return true;
    }
};

}

void add_tests_CollectionWays(UnitTestDatabase& database){
    database.add<Test_CollectionWays>();
}


}
}
}

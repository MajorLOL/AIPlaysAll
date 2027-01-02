/*  AIPlaysAll Trade Collection
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <utility>
#include <QDateTime>
#include <QStringList>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Descriptor.h"
#include "GameConsole/ConsoleHandle.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_TradeCollection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace TradeCollection{

using Collection::SaveId;


std::vector<InstallationBoard> installation_boards(){
    std::vector<InstallationBoard> ret;
    for (const InstanceInfo& info : InstanceRegistry(shared_base_path()).list(QDateTime::currentMSecsSinceEpoch(), false)){
        //  (One that runs a program for two consoles holds two.)
        for (const QString& port : info.board_port.split(',', Qt::SkipEmptyParts)){
            ret.emplace_back(InstallationBoard{info.id.toStdString(), port.trimmed().toStdString()});
        }
    }
    return ret;
}

std::array<std::string, 2> installations_of(
    const std::string& own,
    const std::array<std::string, 2>& ports,
    const std::vector<InstallationBoard>& boards
){
    std::array<std::string, 2> ret{own, ""};
    if (ports[1].empty() || ports[1] == ports[0]){
        return ret;
    }
    for (const InstallationBoard& board : boards){
        //  The own one holds both boards while this program runs.
        if (board.installation == own || board.port != ports[1]){
            continue;
        }
        if (!ret[1].empty() && ret[1] != board.installation){
            //  Two of them used it: no way to tell.
            ret[1].clear();
            return ret;
        }
        ret[1] = board.installation;
    }
    return ret;
}

std::string board_port(GameConsole::ConsoleHandle& console){
    if (console.controllers() == 0){
        return "";
    }
    const std::shared_ptr<ControllerDescriptor> board = console.system_session().controller(0).descriptor();
    if (board == nullptr || board->interface_type != ControllerInterface::SerialPABotBase2){
        return "";
    }
    return static_cast<const SerialPABotBase::SerialPABotBase2_Descriptor&>(*board).name();
}


std::optional<Collection::Save> find_save(
    const std::vector<Collection::Save>& saves,
    const std::string& installation, const std::string& game, const std::string& version
){
    std::optional<Collection::Save> only;
    size_t count = 0;
    for (const Collection::Save& save : saves){
        if (save.id.installation != installation || save.id.game != game){
            continue;
        }
        if (!version.empty() && save.id.version == version){
            return save;
        }
        count++;
        only = save;
    }
    return version.empty() && count == 1 ? only : std::nullopt;
}

Pokemon::TradeGuide::Save guide_save(
    const std::vector<Collection::Save>& saves,
    const std::string& installation, const std::string& game, const std::string& version
){
    Pokemon::TradeGuide::Save ret;
    ret.version = version;
    if (installation.empty()){
        return ret;
    }
    const std::optional<Collection::Save> save = find_save(saves, installation, game, version);
    if (save.has_value()){
        if (ret.version.empty()){
            ret.version = save->id.version;
        }
        ret.have = save->owned();
        ret.hold = save->spare(0);
    }
    return ret;
}


GameList game_list(const std::vector<Collection::Save>& saves, const Pokemon::TradeGuide::Game& game){
    std::vector<const Collection::Save*> of_game;
    for (const Collection::Save& save : saves){
        if (save.id.game == game.id && !save.owned().empty()){
            of_game.emplace_back(&save);
        }
    }
    std::stable_sort(of_game.begin(), of_game.end(), [](const Collection::Save* a, const Collection::Save* b){
        return a->owned().size() > b->owned().size();
    });
    std::array<const Collection::Save*, 2> two{};
    for (const Collection::Save* save : of_game){
        if (two[0] == nullptr){
            two[0] = save;
        }else if (two[1] == nullptr || (two[1]->id.version == two[0]->id.version && save->id.version != two[0]->id.version)){
            two[1] = save;
        }
    }
    //  The versions in their own order.
    auto version = [&](size_t side){
        return two[side] == nullptr ? -1 : Pokemon::TradeGuide::version_index(game, two[side]->id.version);
    };
    if (version(0) == 1 || version(1) == 0){
        if (version(0) != version(1)){
            std::swap(two[0], two[1]);
        }
    }

    GameList ret;
    ret.game = &game;
    for (size_t side = 0; side < 2; side++){
        if (two[side] != nullptr){
            ret.installations[side] = two[side]->id.installation;
            ret.saves[side].version = two[side]->id.version;
            ret.saves[side].have = two[side]->owned();
            ret.saves[side].hold = two[side]->spare(0);
        }
    }
    for (size_t side = 0; side < 2; side++){
        //  Not known: the version that the other one is not.
        if (ret.saves[side].version.empty() && game.two_versions()){
            const int other = Pokemon::TradeGuide::version_index(game, ret.saves[1 - side].version);
            ret.saves[side].version = game.versions[other < 0 ? side : (size_t)(1 - other)].id;
        }
    }
    ret.wishes = Pokemon::TradeGuide::wishes(game, ret.saves);
    return ret;
}


TwoSaves::TwoSaves(Logger& logger, std::string game, const std::array<std::string, 2>& installations)
    : m_logger(logger)
    , m_game(std::move(game))
    , m_installations(installations)
{
    for (size_t c = 0; c < 2; c++){
        const std::string name = "Console " + std::to_string(c);
        if (m_installations[c].empty()){
            m_logger.log(name + " is not in the collection: no other installation used its board.", COLOR_BLUE);
            continue;
        }
        const std::string version = Collection::version(m_installations[c], m_game);
        m_logger.log(
            name + " is installation " + m_installations[c] + " in the collection" +
            (version.empty() ? "." : " (" + version + ")."),
            COLOR_BLUE
        );
    }
}

std::array<Pokemon::TradeGuide::Save, 2> TwoSaves::read() const{
    const std::vector<Collection::Save> all = Collection::saves();
    std::array<Pokemon::TradeGuide::Save, 2> ret;
    for (size_t c = 0; c < 2; c++){
        if (!m_installations[c].empty()){
            ret[c] = guide_save(all, m_installations[c], m_game, Collection::version(m_installations[c], m_game));
        }
    }
    return ret;
}

void TwoSaves::registered(size_t side, const std::string& slug){
    if (!m_installations[side].empty() && !slug.empty()){
        Collection::registered(SaveId{m_installations[side], m_game, ""}, {slug});
    }
}
void TwoSaves::evolved(size_t side, const std::string& from, const std::string& to){
    if (m_installations[side].empty() || from.empty() || to.empty()){
        return;
    }
    const SaveId id{m_installations[side], m_game, ""};
    Collection::gave_away(id, from);
    Collection::caught(id, to);
}
void TwoSaves::moved(size_t from_side, const std::string& slug){
    if (slug.empty()){
        return;
    }
    if (!m_installations[from_side].empty()){
        Collection::gave_away(SaveId{m_installations[from_side], m_game, ""}, slug);
    }
    if (!m_installations[1 - from_side].empty()){
        Collection::caught(SaveId{m_installations[1 - from_side], m_game, ""}, slug);
    }
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_TradeCollection : public UnitTest{
public:
    Test_TradeCollection()
        : UnitTest("AIPlaysAll::TradeCollection - whose save a console plays")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Two = std::array<std::string, 2>;
        //  Installation 2 holds both boards now; 4 used the second one last.
        const std::vector<InstallationBoard> boards{{"1", ""}, {"2", "COM4"}, {"2", "COM8"}, {"4", "COM8"}};
        if (installations_of("2", {"COM4", "COM8"}, boards) != Two{"2", "4"}){
            return "The second console is the one of installation 4.";
        }
        if (installations_of("2", {"COM4", "COM9"}, boards) != Two{"2", ""} ||
            installations_of("2", {"COM4", ""}, boards) != Two{"2", ""} ||
            installations_of("2", {"COM4", "COM4"}, boards) != Two{"2", ""}
        ){
            return "A board that nobody used is no installation.";
        }
        if (installations_of("2", {"COM4", "COM8"}, {{"4", "COM8"}, {"5", "COM8"}}) != Two{"2", ""}){
            return "A board that two of them used says nothing.";
        }

        Collection::Save fire;
        fire.id = SaveId{"2", "PokemonFRLG", "firered"};
        fire.species["ekans"].boxes = 1;
        fire.species["pidgey"].caught = true;
        Collection::Save leaf;
        leaf.id = SaveId{"2", "PokemonFRLG", "leafgreen"};
        leaf.species["vulpix"].boxes = 2;
        const std::vector<Collection::Save> one{fire};
        const std::vector<Collection::Save> two{fire, leaf};

        Pokemon::TradeGuide::Save save = guide_save(one, "2", "PokemonFRLG", "");
        if (save.version != "firered" || save.have != std::set<std::string>{"ekans", "pidgey"} || save.hold != std::set<std::string>{"ekans"}){
            return "The only save there is was not taken.";
        }
        save = guide_save(two, "2", "PokemonFRLG", "leafgreen");
        if (save.have != std::set<std::string>{"vulpix"}){
            return "The save of the chosen version was not taken.";
        }
        if (!guide_save(two, "2", "PokemonFRLG", "").have.empty() ||
            !guide_save(one, "2", "PokemonFRLG", "leafgreen").have.empty() ||
            !guide_save(one, "3", "PokemonFRLG", "").have.empty() ||
            !guide_save(one, "", "PokemonFRLG", "").have.empty()
        ){
            return "A save was taken that is not the right one.";
        }

        //  The list of a game: the two versions in their order, and of each the fullest.
        const Pokemon::TradeGuide::Game& game = *Pokemon::TradeGuide::find_game("PokemonFRLG");
        Collection::Save more = leaf;
        more.id.installation = "3";
        more.species["haunter"].boxes = 1;
        more.species["pidgey"].boxes = 1;
        GameList list = game_list({more, fire, leaf}, game);
        if (list.installations != Two{"2", "3"} || list.saves[0].version != "firered" || list.saves[1].version != "leafgreen"){
            return "The list is not that of FireRed and the fullest LeafGreen.";
        }
        auto wish = [&](const std::string& slug, int side) -> const Pokemon::TradeGuide::Wish*{
            for (const Pokemon::TradeGuide::Wish& found : list.wishes){
                if (found.slug == slug && found.side == side){
                    return &found;
                }
            }
            return nullptr;
        };
        if (wish("vulpix", 0) == nullptr || !wish("vulpix", 0)->ready() || wish("ekans", 1) == nullptr || !wish("ekans", 1)->ready()){
            return "What the other version has is not on the list.";
        }
        if (wish("gengar", 0) == nullptr || wish("gengar", 0)->give != "haunter" || wish("gengar", 0)->from != 1){
            return "Gengar comes from the Haunter of LeafGreen.";
        }
        list = game_list({more}, game);
        if (list.installations != Two{"", "3"} || list.saves[0].version != "firered" || !list.known()){
            return "The one that is not known is the other version.";
        }
        list = game_list({}, game);
        if (list.known() || list.saves[0].version != "firered" || list.saves[1].version != "leafgreen" || list.wishes.empty()){
            return "Nothing known: the list is everything that needs a trade.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_TradeCollection>();
}


}
}
}

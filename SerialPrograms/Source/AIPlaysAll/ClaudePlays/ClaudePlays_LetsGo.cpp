/*  AIPlaysAll AI Plays: what the program tells the AI of Let's Go, Pikachu! and Let's Go, Eevee!
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include "ClaudePlays_LetsGo.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

class LetsGoExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Let's Go, Pikachu! and Let's Go, Eevee! (what it is about)";
    }

    virtual std::string instructions() const override{
        return
            "- Wild Pokemon walk around on the field: walk around them, since a catch cannot be made here. There are no "
            "wild battles to train in, except with a few that stand in the way (Snorlax, the legendary Pokemon). "
            "Experience comes from trainers: battle every one on the way, and look at the level of the next gym first.\n"
            "- The whole team gets experience from each battle, also who did not fight. Candies (in the bag, from "
            "Professor Oak) make a Pokemon stronger for good. The box is in the bag: the team can be changed anywhere "
            "outside a battle.\n"
            "- The menu (X): the party, the bag, the Pokedex, saving and options, and the partner (Pikachu or Eevee). The "
            "partner always walks along, and learns Secret Techniques instead of the old field moves, each used from the "
            "partner's menu or with A in front of the place: Chop Down for a small tree (the captain of the S.S. Anne in "
            "Vermilion), Light Up for a dark cave (Professor Oak's aide on Route 2), Sky Dash to fly to a town (outside "
            "the Celadon Game Corner, after the Rocket Hideout), Strong Push for boulders (the Safari Zone Warden in "
            "Fuchsia, for his Gold Teeth), Sea Skim over water (a man with a Lapras in front of GO Park in Fuchsia).\n"
            "- A Pokemon Center heals for free. When the whole team faints, the player wakes up there with less money.\n"
            "- The story is that of Kanto. The gyms, with the highest level of the leader and what the door asks for: Pewter, Brock "
            "(Rock) 12, a Grass or Water type; Cerulean, Misty (Water) 19, a Pokemon of level 15; Vermilion, "
            "Lt. Surge (Electric) 26, Chop Down; Celadon, Erika (Grass) 34, a cute Pokemon (the partner is one); Fuchsia, "
            "Koga (Poison) 44, 50 species caught; Saffron, Sabrina (Psychic) 44, a Pokemon of level 45, after Team Rocket "
            "is gone from Silph Co.; Cinnabar, Blaine (Fire) 48, the Secret Key from the Pokemon Mansion; Viridian, "
            "Giovanni (Ground) 50, after the other seven. Then the Elite Four, 51 to 55, and the Champion, 57.\n"
            "- Koga's door is where a session without catching ends: say so, and let the user catch the 50 species.\n";
    }

    virtual std::string sees() override{ return ""; }
};

}   //  namespace


std::unique_ptr<GameExpert> make_lets_go_expert(){
    return std::make_unique<LetsGoExpert>();
}


}
}
}

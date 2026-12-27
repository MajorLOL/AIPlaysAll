/*  Pokemon RSE Egg Hunt Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <deque>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EggSession.h"
#include "PokemonRSE_EggHuntSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace EggHuntNumbers;


namespace{


class EggHuntSession{
public:
    EggHuntSession(EggHuntIO& io, const EggHuntConfig& config)
        : m_io(io)
        , m_config(config)
    {}

    EggHuntResult run();

private:
    //  The hunt is over. (Thrown and caught in here only.)
    struct Finished{
        EggHuntResult::End end;
        int slot;
        bool egg;
    };
    //  An egg that was taken after the reset, and that nobody knows of yet
    //  whether it is shiny.
    struct Egg{
        int slot;
        int steps;      //  since it was taken
    };

    void start();
    void play_round();
    void take(const char* giver);
    bool visit_man();
    void read_parents(const std::string& text);
    void nobody_at_the_save(const char* text);
    void judge_hatched();
    EggHuntLook careful_look(int slot);
    //  Not shiny: true. Shiny, or it could not be told: the hunt is over.
    void judge(int slot, const EggHuntLook& look);
    //  Called while that error is being handled.
    void after_error(const OperationFailedException& error);

private:
    EggHuntIO& m_io;
    const EggHuntConfig m_config;
    EggHuntStats m_stats;

    int m_party = 0;        //  At the save.
    int m_wanted = 0;       //  Eggs in a round.
    bool m_started = false;
    bool m_parents_known = false;

    //  This round.
    int m_taken = 0;
    std::deque<Egg> m_eggs;
    int m_errors = 0;       //  In a row.
    int m_silent = 0;       //  Nobody at the save, in a row.
};


EggHuntLook EggHuntSession::careful_look(int slot){
    EggHuntLook look;
    for (int attempt = 0; attempt < 3; attempt++){
        look = m_io.look(slot);
        const bool told = look.kind == EggHuntLook::Kind::EGG ||
            (look.kind == EggHuntLook::Kind::POKEMON && look.shiny != EggHuntLook::Shiny::UNKNOWN);
        if (told){
            break;
        }
        m_io.log("Party slot " + std::to_string(slot) + " could not be read. Looking again.", EggHuntLog::WARNING);
    }
    return look;
}

void EggHuntSession::judge(int slot, const EggHuntLook& look){
    const bool egg = look.kind == EggHuntLook::Kind::EGG;
    switch (look.shiny){
    case EggHuntLook::Shiny::NO:
        m_io.looked(slot, look);
        m_io.log(
            std::string(egg ? "The egg" : "The Pokemon") + " in party slot " + std::to_string(slot) + " is not shiny.",
            EggHuntLog::INFO
        );
        return;
    case EggHuntLook::Shiny::YES:
        m_stats.shinies++;
        m_io.looked(slot, look);
        throw Finished{EggHuntResult::End::SHINY, slot, egg};
    case EggHuntLook::Shiny::UNKNOWN:
        break;
    }
    throw Finished{EggHuntResult::End::UNCLEAR, slot, egg};
}


//  An egg hatched, or may have. They hatch in the order in which they were
//  taken: up to the first that is still an egg.
void EggHuntSession::judge_hatched(){
    while (!m_eggs.empty()){
        const int slot = m_eggs.front().slot;
        const EggHuntLook look = careful_look(slot);
        if (look.kind == EggHuntLook::Kind::UNCLEAR){
            m_io.fail("Unable to read party slot " + std::to_string(slot) + ".");
        }
        if (look.kind == EggHuntLook::Kind::EGG){
            return;
        }
        m_stats.hatched++;
        judge(slot, look);
        m_eggs.pop_front();
        m_io.stats_changed(m_stats);
    }
}


//  An egg was handed over: see that it is there. (On mGBA this tells already
//  whether it is shiny.)
void EggHuntSession::take(const char* giver){
    const int slot = m_party + m_taken + 1;
    const EggHuntLook look = careful_look(slot);
    if (look.kind != EggHuntLook::Kind::EGG){
        m_io.fail(
            std::string("After the talk with ") + giver + " there is no egg in party slot " + std::to_string(slot) + "."
        );
    }
    m_taken++;
    m_stats.eggs++;
    m_io.log(std::string("An egg from ") + giver + ", in party slot " + std::to_string(slot) + ".", EggHuntLog::EVENT);
    if (look.shiny == EggHuntLook::Shiny::UNKNOWN){
        m_eggs.push_back(Egg{slot, 0});
    }else{
        judge(slot, look);
    }
    m_io.stats_changed(m_stats);
}


//  Nobody to talk to where the save is. Once more after a reset first: a press
//  can get lost.
void EggHuntSession::nobody_at_the_save(const char* text){
    if (++m_silent < 3){
        m_io.fail(text);
    }else{
        m_io.fail_setup(text);
    }
}


//  What the Day-Care Man says of the parents. (The words are those of FireRed.)
void EggHuntSession::read_parents(const std::string& text){
    using PokemonFRLG::DaycareParents;
    if (m_parents_known){
        return;
    }
    const char* problem = nullptr;
    const char* chance = nullptr;
    switch (PokemonFRLG::read_daycare_parents(text)){
    case DaycareParents::UNKNOWN:   return;
    case DaycareParents::NONE:      problem = "there are no Pokemon at the Day Care"; break;
    case DaycareParents::ONE:       problem = "there is only one Pokemon at the Day Care"; break;
    case DaycareParents::NO_EGGS:   problem = "the two Pokemon at the Day Care do not make eggs together"; break;
    case DaycareParents::FEW:       chance = "20%"; break;
    case DaycareParents::SOME:      chance = "50%"; break;
    case DaycareParents::MANY:      chance = "70%"; break;
    }
    if (problem != nullptr){
        m_io.fail_setup(std::string("The Day-Care Man says that ") + problem + ".");
    }
    m_parents_known = true;
    m_io.log(std::string("The parents make an egg in ") + chance + " of the tries (every 256 steps).", EggHuntLog::EVENT);
}


//  To the Day-Care Man and back to the line. False: he had no egg.
bool EggHuntSession::visit_man(){
    std::string text;
    EggHuntTalk talk = EggHuntTalk::NOBODY;
    for (int attempt = 0; attempt < 3 && talk == EggHuntTalk::NOBODY; attempt++){
        if (m_io.go_to_giver()){
            judge_hatched();
        }
        talk = m_io.talk(text);
    }
    if (talk == EggHuntTalk::NOBODY){
        m_io.fail("The Day-Care Man does not answer.");
    }
    if (talk == EggHuntTalk::EGG){
        take("the Day-Care Man");
    }else{
        read_parents(text);
    }
    return talk == EggHuntTalk::EGG;
}


//  The first look at the save.
void EggHuntSession::start(){
    m_party = m_io.party_count();
    if (m_party < 1 || m_party > 6){
        m_io.fail("Unable to count the party.");
    }
    if (m_party == 6){
        m_io.fail_setup("The party is full: an egg needs a free place. Put a Pokemon in the PC and save again.");
    }
    const int room = 6 - m_party;
    m_wanted = 1;
    if (m_config.place == EggHuntPlace::DAY_CARE){
        m_wanted = m_config.eggs <= 0 ? room : std::min(m_config.eggs, room);
        //  An egg that waits now is the same one after every reset.
        std::string text;
        EggHuntTalk talk = EggHuntTalk::NOBODY;
        for (int attempt = 0; attempt < 3 && talk == EggHuntTalk::NOBODY; attempt++){
            m_io.go_to_giver();
            talk = m_io.talk(text);
        }
        if (talk == EggHuntTalk::NOBODY){
            nobody_at_the_save(
                "The Day-Care Man does not answer. Save the game right in front of the door of the Day Care on Route 117."
            );
        }
        m_silent = 0;
        if (talk == EggHuntTalk::EGG){
            m_io.fail_setup(
                "An egg was waiting at the Day-Care Man. It would be the same egg after every reset, so it cannot "
                "become shiny. The program took it: hatch it or put it in the PC, save again and start again."
            );
        }
        read_parents(text);
    }
    m_io.log(
        "Eggs before each reset: " + std::to_string(m_wanted) + ". Pokemon in the party: " + std::to_string(m_party) + ".",
        EggHuntLog::EVENT
    );
    m_started = true;
}


void EggHuntSession::play_round(){
    if (m_config.place == EggHuntPlace::LAVARIDGE){
        std::string text;
        EggHuntTalk talk = EggHuntTalk::NOBODY;
        for (int attempt = 0; attempt < 3 && talk == EggHuntTalk::NOBODY; attempt++){
            talk = m_io.talk(text);
        }
        if (talk == EggHuntTalk::NOBODY){
            nobody_at_the_save(
                "Nobody answers. Save the game right below the old woman with the egg in Lavaridge Town, facing her."
            );
        }
        m_silent = 0;
        if (talk == EggHuntTalk::NO_EGG){
            m_io.fail_setup("She offers no egg. She has only one for each save, and it was taken already.");
        }
        take("the old woman");
    }

    if (m_taken < m_wanted || !m_eggs.empty()){
        if (m_io.go_to_line()){
            judge_hatched();
        }
    }
    int since_visit = 0;
    int visits = 0;
    while (m_taken < m_wanted || !m_eggs.empty()){
        if (m_taken < m_wanted && since_visit >= STEPS_PER_VISIT){
            since_visit = 0;
            if (visit_man()){
                visits = 0;
            }else if (++visits >= MOST_VISITS){
                m_io.fail("The Day-Care Man had no egg " + std::to_string(visits) + " times in a row.");
            }
            if (m_taken >= m_wanted && m_eggs.empty()){
                break;
            }
            if (m_io.go_to_line()){
                judge_hatched();
            }
            continue;
        }

        int made = 0;
        const bool scene = m_io.walk(m_taken < m_wanted ? STEPS_PER_VISIT - since_visit : STEPS_PER_VISIT, made);
        since_visit += made;
        for (Egg& egg : m_eggs){
            egg.steps += made;
        }
        if (scene){
            judge_hatched();
        }else if (!m_eggs.empty() && m_eggs.front().steps >= MOST_STEPS){
            //  Its scene was missed?
            const int slot = m_eggs.front().slot;
            judge_hatched();
            if (!m_eggs.empty() && m_eggs.front().slot == slot){
                m_io.fail("The egg in party slot " + std::to_string(slot) + " did not hatch.");
            }
        }
        m_io.stats_changed(m_stats);
    }
}


//  After an error: a last look at what may have hatched, before the reset takes
//  it away.
void EggHuntSession::after_error(const OperationFailedException& error){
    m_stats.errors++;
    m_io.stats_changed(m_stats);
    bool looked = true;
    try{
        m_io.back_to_field();
        judge_hatched();
    }catch (OperationFailedException&){
        looked = false;
    }
    const bool may_have_hatched = !m_eggs.empty() && m_eggs.front().steps >= FEWEST_STEPS;
    if (++m_errors >= 3 || (!looked && may_have_hatched)){
        throw;
    }
    m_io.recovered(error.message());
}


EggHuntResult EggHuntSession::run(){
    EggHuntResult ret;
    try{
        while (true){
            m_io.reset();
            m_taken = 0;
            m_eggs.clear();
            try{
                if (!m_started){
                    start();
                }
                play_round();
                m_errors = 0;
            }catch (OperationFailedException& e){
                after_error(e);
            }
            if (m_config.max_resets > 0 && m_stats.resets >= m_config.max_resets){
                break;
            }
            m_stats.resets++;
            m_io.stats_changed(m_stats);
        }
        ret.end = EggHuntResult::End::RESET_LIMIT;
    }catch (Finished& finished){
        ret.end = finished.end;
        ret.slot = finished.slot;
        ret.egg = finished.egg;
    }
    m_io.stats_changed(m_stats);
    ret.stats = m_stats;
    return ret;
}


}   //  namespace



EggHuntResult run_egg_hunt(EggHuntIO& io, const EggHuntConfig& config){
    return EggHuntSession(io, config).run();
}



}
}
}

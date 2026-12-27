/*  AIPlaysAll Azur Lane: how the program plays it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The rules of the programs of AIPlaysAll_AzurLane.h, against the Host of
 *  AIPlaysAll_PhoneGame.h: what is on the screen (by its English words), and
 *  what to touch then. Sorties are the game's own Auto-Search: the program
 *  starts them, answers what comes in between and starts the next.
 *
 *  It never spends Gems or money, and never retires or enhances a ship: a full
 *  dock, tired ships and too little Oil end the program with what to do.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_AzurLanePlay_H
#define PokemonAutomation_AIPlaysAll_AzurLanePlay_H

#include <functional>
#include <vector>
#include <QString>
#include "AIPlaysAll_PhoneGamePlayer.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace AzurLane{


extern const char* const PACKAGE;       //  the English version


enum class Place{
    UNKNOWN,
    LOADING,
    TITLE,          //  the title, which wants a touch
    IDLE,           //  the clock over the home screen
    HOME,
    SORTIES,        //  what BATTLE opens: the campaign, the raids, the exercises
    CHAPTER,        //  a chapter's map with its stages
    STAGE,          //  the window of a stage
    FLEET,          //  its choice of fleets
    MAP,            //  a sortie goes on
    FORMATION,      //  the page before a single battle
    SORTIE_DONE,    //  the end of an Auto-Search: Exit and Continue
    DOCK_FULL,
    DOCK,           //  the list of the ships, also the one to retire them
    COMMISSIONS,
    MISSIONS,
};
const char* place_name(Place place);
Place place_of(const PhoneGame::Screen& screen);


enum class Event{
    SORTIE,
    COMMISSION,
    COLLECTED,
    STILL_BUSY,     //  a sortie that goes on
};

struct PlayOptions{
    //  May the game download its data when it asks for that?
    bool download = true;
    std::function<void(Event)> happened;
};

struct RoundOptions{
    bool commissions = true;
    bool missions = true;
};


class AzurLanePlayer : public PhoneGame::Player{
public:
    AzurLanePlayer(PhoneGame::Host& host, PlayOptions options);

    virtual bool costs_money(const PhoneGame::Screen& screen) const override;

    //  Starts the game (or brings it to the front) and goes on until its home screen.
    void start();
    //  Back to the home screen from wherever it is.
    void go_home(double seconds = 120);

    //  From the window of a stage that is open: its Auto-Search, so many times (0: until something ends it). How many were done.
    int repeat_stage(int times);
    //  Each part from the home screen; what did not work out is in "missed".
    void daily_round(const RoundOptions& options, QStringList& missed);

protected:
    virtual bool answer_own(const PhoneGame::Screen& screen) override;

private:
    void happened(Event event);

    void do_commissions();
    //  Starts what can be started on the open tab. How many were started.
    int start_commissions();
    void collect_missions();

    const PlayOptions m_options;
    //  The game is being started: an unknown screen may be its title.
    bool m_starting = false;
    //  A question that the program does not know, how often it came and when last.
    QString m_unknown_question;
    int m_unknown_times = 0;
    double m_unknown_at = 0;
};


void add_tests_AzurLane(UnitTestDatabase& database);


}
}
}
#endif

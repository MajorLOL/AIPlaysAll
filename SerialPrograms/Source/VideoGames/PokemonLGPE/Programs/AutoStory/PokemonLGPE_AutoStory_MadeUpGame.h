/*  Pokemon LGPE AutoStory: a made-up Let's Go for the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  It plays the story of PokemonLGPE_AutoStoryData.h from the side of the game:
 *  a world to walk through, painted from the brightness of the walks, with
 *  walls beside them, and talks, questions, battles, wild Pokemon, menus and
 *  the keyboard, drawn as the program reads them. There is no picture of the
 *  game in it. The clock is its own, so an hour of the game takes seconds.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStory_MadeUpGame_H
#define PokemonAutomation_PokemonLGPE_AutoStory_MadeUpGame_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonLGPE_AutoStoryBackend.h"
#include "PokemonLGPE_AutoStoryRoute.h"
#include "PokemonLGPE_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


class MadeUpLetsGo : public LgpeStoryBackend{
public:
    struct Settings{
        uint32_t seed = 1;
        //  Between two pictures.
        double picture_ms = 80;
        //  Tiles a second.
        double speed = 3.8;
        //  How far the player can be from the walk, in tiles.
        double corridor = 0.9;
        //  The way to swing that throws a ball.
        size_t throw_way = 2;
        //  How often a ball that hits catches.
        double catch_chance = 0.6;
        //  How often a ball does not hit.
        double miss_chance = 0.2;
        //  Trainers and wild Pokemon on the way, for each 100 tiles.
        double meets = 5;
        //  How far the nurse stands to the right of the door, in tiles.
        double nurse = 0;
        //  This user has a save already: no new game.
        bool has_save = false;
        //  The partner is Eevee: it has no electric move, and can choose from
        //  three moves of the teacher.
        bool eevee = false;
        //  Two against two: the cursor of the second menu starts on BACK.
        bool starts_on_back = false;
        //  The teacher has nothing to teach.
        bool no_lesson = false;
        //  The clerk of the Poke Mart does not sell anything.
        bool no_shop = false;
        int money = 30000;
        //  The first visits to the gym of Sabrina no Pokemon has the level for it.
        size_t too_weak = 0;
        //  The doors of a lift open for an A, and not for who walks against them.
        bool lift_wants_a = false;
        //  The first battles against Lt. Surge are lost.
        size_t loses = 0;
        //  The partner stands on light ground: no arrow of a cursor is seen there.
        bool light_partner = false;
        //  The technique that the cursor is on when their page opens.
        size_t technique = 1;
        //  The kinds of Pokemon that are caught already where start_at() starts.
        size_t kinds = 10;
    };
    MadeUpLetsGo(CancellableScope& scope, Settings settings);

    //  Turns the game on, for a new game.
    void start_new_game();
    //  At the start of a checkpoint ("01.04"), as if the story was played up to there.
    void start_at(const std::string& checkpoint_id);
    //  At the first step of this type in the checkpoint, or the one after "skip" others.
    void start_at_step(const std::string& checkpoint_id, StepType type, size_t skip = 0);
    //  Back to the last save. False: there is none.
    bool load_save();

    //  The checkpoint that the player is in, "" at the end of the story.
    std::string checkpoint() const;
    size_t saves() const{ return m_saves; }
    size_t caught() const{ return m_caught; }
    size_t kinds() const{ return m_kinds.size(); }
    //  As before the first of them was caught.
    void forget_kinds(){ m_kinds.clear(); }
    size_t battles() const{ return m_battles; }
    size_t wild_met() const{ return m_wild_met; }
    //  How often the player stepped beside the walk where arrows on the floor are.
    size_t wrong_tiles() const{ return m_wrong_tiles; }
    size_t wrong_floors() const{ return m_wrong_floors; }
    //  Puts the player elsewhere on the walk, this far along it, and nobody is in
    //  the way anymore.
    void carry_player(double along);
    //  Flights, and those to another town.
    size_t flights() const{ return m_flights; }
    size_t wrong_flights() const{ return m_wrong_flights; }
    //  Visits to a nurse.
    size_t healed() const{ return m_healed; }
    bool options_set() const{ return m_options == std::vector<int>{0, 0, 1, 1, 1, 0, 0, 0}; }
    bool knows_double_kick() const{ return m_double_kick; }
    //  The electric move of the teacher in Cerulean City, in the second place.
    bool knows_lesson() const{ return m_lesson; }
    //  That of the teacher in Celadon City.
    bool knows_move_against_grass() const{ return m_against_grass; }
    //  How often the player closed the page of the party for somebody who wants to
    //  see a Pokemon.
    size_t showed_nothing() const{ return m_showed_nothing; }
    size_t battles_of_two() const{ return m_battles_of_two; }
    //  The quiz of Blaine, and questions like those before the sea: how many there
    //  were, and how many got the wrong answer.
    size_t quiz_questions() const{ return m_quiz_questions; }
    size_t wrong_answers() const{ return m_wrong_answers; }
    //  What was bought in the Poke Mart: how many of each row of its list.
    const std::map<size_t, int>& bought() const{ return m_bought; }
    const std::vector<std::string>& names() const{ return m_names; }
    double minutes() const{ return m_ms / 60000; }
    //  From now on nothing moves the player for this long.
    void freeze_player(double ms){ m_frozen_until = m_ms + ms; }
    const std::vector<std::string>& lines() const{ return m_lines; }
    ImageRGB32 draw() const;

    virtual StoryLook look() override;
    virtual void steer(double degrees, double tilt) override;
    virtual void let_go() override;
    virtual std::string wild_name() override;
    virtual StoryResult type_name(const std::string& name) override;
    virtual void swing(size_t way) override;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override;
    virtual void log(std::string_view line) override;
    virtual CancellableScope& scope() override;


private:
    //  Something on the screen instead of the world.
    struct Card{
        StoryShows shows = StoryShows::OTHER;
        bool battle = false;
        bool experience = false;
        //  The card before those: how much experience a catch gives.
        bool bonus = false;
        //  How long it stays by itself. 0: until a button.
        double ms = 0;
        size_t rows = 0;
        size_t cursor = 0;
        //  A, on the row of the cursor. It says whether the card goes away. None: it does.
        std::function<bool(size_t row)> a = {};
        //  B. None: like A for a text, and nothing for the others.
        std::function<bool()> b = {};
        std::function<bool(size_t row, double degrees)> flick = {};
        //  When it goes away by itself or by a button.
        std::function<void()> then = {};
        //  The opponent's HP on the screen.
        std::optional<double> hp = {};
        //  CATCH_MENU: the first one of the game. Only "Get ready" can be chosen.
        bool first = false;
        //  PAGE: the partner at play.
        bool partner = false;
        //  MAP: where the cursor is.
        StoryMapSquare square = {};
        //  BATTLE_MENU, MOVES: of the second Pokemon, two against two.
        bool second = false;
        //  LEARN: the new move.
        Color type = Color(222, 95, 135);
    };
    //  The brightness of the ground around a walk, a cell each quarter tile.
    //  A walk that comes along the same place twice does not always put it at
    //  the same spot, so each part of it has its own.
    struct Ground{
        int left = 0;
        int bottom = 0;
        int width = 0;
        int height = 0;
        std::vector<float> cells;
        float at(double x, double y) const;
    };
    enum class Who{
        WILD,
        TRAINER,
        //  A circle on the floor, that heals the party.
        CIRCLE,
        //  Says the same each time, and lets nobody past.
        GUARD,
    };
    struct Meet{
        double along;
        Who who;
    };

    static std::vector<const StepData*> all_steps();
    //  The walk that the player can go along.
    const WalkData* walk_now() const;
    const Ground& ground() const;
    const Route& route() const;
    void enter_step(bool keep_place);
    void next_step(bool keep_place = false);
    void place_player(const GroundPoint& at);

    void advance(double ms);
    void move(double ms);
    //  An arrow on the floor moves the player. False: none does.
    bool slide(double ms);
    void move_inside(const GroundPoint& way);
    void ask_nurse();
    void ask_teacher();
    void ask_clerk();
    Card clerk_asks();
    Card shop_list();
    Card shop_amount(size_t row);
    //  Somebody wants to see a Pokemon of the party.
    void ask_for_pokemon();
    //  The doors of a lift open.
    void enter_lift();
    //  In a Pokemon Center: m_at is seen from its door.
    bool inside() const;
    //  The whole party fainted: into a Pokemon Center, far from the story.
    void lose();
    void check_place();
    void button(Button button);
    void flick(double degrees);
    void close_card();

    void show(Card card);                           //  After the ones that wait.
    void show_first(std::vector<Card> cards);       //  Before them.
    static Card text(bool battle = false);
    static Card pause(StoryShows shows, double ms);
    Card question(std::function<void(bool yes)> answer, bool battle = false);
    //  "right": the row of the right answer, or 6: any is.
    Card quiz_question(size_t rows, size_t right);

    std::vector<Card> battle_cards(size_t opponents, bool rock);
    Card battle_menu();
    void use_move(size_t slot);
    //  Two against two.
    Card two_menu(bool second);
    Card two_moves(bool second);
    Card two_targets(bool second);
    void use_two();
    Color type_of(size_t slot) const;
    std::vector<Card> learn_cards();
    void meet_wild(bool scripted);
    Card catch_menu(bool scripted);
    Card ball_in_hand(bool scripted);
    void ball_hits(bool scripted);

    void open_menu();
    void open_options();
    //  The pages of the partner, and the map for its Sky Dash.
    void visit_partner();
    Card partner_page();
    Card techniques();
    Card map();
    double chance();


private:
    CancellableScope& m_scope;
    const Settings m_settings;
    std::mt19937 m_random;
    double m_ms = 0;

    std::vector<const StepData*> m_steps;
    size_t m_step = 0;
    GroundPoint m_at;
    double m_along = 0;
    double m_degrees = 0;
    double m_tilt = 0;
    double m_frozen_until = -1;
    std::vector<Meet> m_meets;
    std::optional<size_t> m_slide;  //  Of Route::slides().
    size_t m_next_slide = 0;
    double m_slide_ends = -1e9;
    size_t m_wrong_tiles = 0;
    size_t m_wrong_floors = 0;
    size_t m_flights = 0;
    size_t m_wrong_flights = 0;
    size_t m_menu_cursor = 0;       //  The menu opens where it was closed.
    size_t m_menu_icon = 0;         //  Below the partner.
    double m_walked = 0;            //  In the grass.
    size_t m_to_catch = 0;

    std::deque<Card> m_cards;
    double m_card_ms = 0;           //  How long the first of them shows.

    struct Fight{
        size_t opponents = 0;
        bool rock = false;
        bool grass = false;
        double hp = 1;
        size_t cursor = 0;
        size_t turns = 0;
        bool fainted = false;
        //  Two against two.
        struct Plan{
            size_t slot = 0;
            size_t target = 0;
        };
        std::array<double, 2> both{1, 1};
        std::array<Plan, 2> plans{};
    } m_fight;
    std::string m_wild;
    bool m_learnt_asked = false;
    bool m_lost = false;
    size_t m_times_lost = 0;

    //  The kinds that are caught, with the partner.
    std::set<std::string> m_kinds;

    struct Save{
        size_t step;
        GroundPoint at;
        std::set<std::string> kinds;
    };
    size_t m_saves = 0;
    std::optional<Save> m_save;
    size_t m_caught = 0;
    size_t m_battles = 0;
    size_t m_wild_met = 0;
    bool m_told_to_throw = false;
    size_t m_healed = 0;
    bool m_double_kick = false;
    bool m_lesson = false;
    bool m_against_grass = false;
    size_t m_showed_nothing = 0;
    size_t m_battles_of_two = 0;
    size_t m_quiz_questions = 0;
    size_t m_wrong_answers = 0;
    std::map<size_t, int> m_bought;
    int m_amount = 1;
    size_t m_times_too_weak = 0;
    bool m_guarded = false;
    std::vector<int> m_options;
    std::vector<std::string> m_names;
    std::vector<std::string> m_lines;
    mutable std::map<std::pair<const WalkData*, int>, std::unique_ptr<Ground>> m_grounds;
};



}
}
}
#endif

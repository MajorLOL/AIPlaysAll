/*  AIPlaysAll Arknights: the tests, with a made-up game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsRecruit.h"
#include "AIPlaysAll_ArknightsOperators.h"
#include "AIPlaysAll_ArknightsStrategies.h"
#include "AIPlaysAll_ArknightsWorkshop.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


const QColor DARK(30, 30, 30);
const QColor LIGHT(235, 235, 235);
const QColor BLUE(0, 110, 210);


//  Arknights, as far as the program knows it: its screens, the words on them and where they lead.
class PretendArknights : public PretendGame{
public:
    enum class At{
        TITLE, SUPPLY, HOME, EXIT, STAGE, SQUAD, BATTLE, RESULTS, SANITY_POTIONS, SANITY_PRIME,
        RECRUIT, TAGS, HIRING, RARE_QUESTION, REFRESH, BASE, BASE_LIST, LEAVE_BASE, FRIENDS, FRIEND_BASE, STORE, CREDITS,
        MISSIONS, TERMINAL, SHOP_QUESTION, NETWORK, DOWNLOAD, SIGNED_OUT, AUTO_ERROR, ABANDON, FAILED,
        RECORD, NO_DOWNLOAD, CONFIRM_LOST, CARD,
    };

    PretendArknights()
        : PretendGame(1600, 720)
    {}

    At at = At::HOME;
    int sanity = 30;
    int cost = 6;
    int in_a_row = 1;               //  battles that one start plays (in the cost)
    int row_with_auto = 0;          //  the same, only while Auto Deploy is on (not in the cost)
    double digit_lost_until = 0;    //  the first digit of the Sanity is not read (171 is 71)
    int potions = 0;
    bool prime_only = false;
    bool auto_on = false;
    bool auto_there = true;
    bool network_error = false;
    int battles = 0;
    double battle_until = 0;
    bool reward = false;            //  "Resource Gained" over the screen

    //  What can go wrong with a battle.
    bool stands_still = false;
    bool signed_out = false;
    bool refused = false;
    int auto_errors = 0;
    int settled = 0;
    bool lost_record = false;       //  the results do not reach the server
    bool strange_question = false;
    bool only_a_line = false;       //  Auto Deploy says that it went wrong, and the battle goes on
    bool download_fails = false;
    int deaf = 0;                   //  touches on a potion, on Hire and on Confirm that do not arrive
    bool offline_at_confirm = false;
    bool new_friends = false;       //  the list of friends where the house is farther to the right
    double download_until = 0;
    bool flapping = false;          //  a download and a lost connection, in turns

    int prime_spent = 0;
    int potions_used = 0;
    int taken_over = 0;
    int lost_by_hand = 0;

    //  The four slots: 0 empty, 1 running, 2 done.
    int rooms[4] = {0, 0, 1, 2};
    std::vector<std::vector<std::string>> offers;
    //  The tags of the open slot. (Everyday ones, once the test's own are used up.)
    const std::vector<std::string>& offer() const{
        static const std::vector<std::string> EVERYDAY{"Guard", "Melee", "Sniper", "Ranged", "Defender"};
        return offers.empty() ? EVERYDAY : offers.front();
    }
    void next_offer(){
        if (!offers.empty()){
            offers.erase(offers.begin());
        }
    }
    int slot = 0;
    int hours = 1;
    std::vector<bool> tag_on;
    int refreshes = 1;
    double refresh_takes = 0;       //  the server is slow with the new tags
    double new_tags_at = -1;
    int permits = 316;
    std::vector<std::vector<std::string>> chosen;
    int hired = 0;

    int base_ready = 3;
    int visits = 0;
    bool credits_claimed = false;
    int daily = 1;
    int weekly = 1;
    bool week_tab = false;

    void go(At where){
        at = where;
        clock += 0.5;
    }
    //  The game's question: a light band, and under it a dark half with a cross and a red one with a tick. Or with words.
    bool with_words = false;
    void question(std::vector<Item>& ret, const QString& text, std::function<void()> yes, std::function<void()> no){
        if (!with_words){
            ret.push_back(Item{"", QRect(0, 163, 1600, 293), nullptr, LIGHT});
            ret.push_back(item(text, 0.5, 0.45, nullptr, LIGHT));
            ret.push_back(Item{"", QRect(0, 462, 800, 71), std::move(no), DARK});
            ret.push_back(Item{"", QRect(800, 462, 800, 71), std::move(yes), QColor(150, 20, 20)});
            return;
        }
        ret.push_back(item(text, 0.5, 0.45));
        ret.push_back(item("Cancel", 0.35, 0.68, std::move(no)));
        ret.push_back(item("Confirm", 0.65, 0.68, std::move(yes)));
    }

    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        if (reward){
            ret.push_back(item("Resource Gained", 0.5, 0.25));
            return ret;
        }
        switch (at){
        case At::TITLE:
            ret.push_back(item("START", 0.5, 0.94, [this]{ go(At::SUPPLY); }));
            ret.push_back(item("User Center", 0.1, 0.94));
            break;
        case At::SUPPLY:
            ret.push_back(item("Daily Supply", 0.3, 0.2));
            ret.push_back(item("Day 25", 0.5, 0.5));
            break;
        case At::HOME:
            ret.push_back(item("Terminal", 0.70, 0.27, [this]{ go(At::TERMINAL); }, LIGHT));
            ret.push_back(item("Squads", 0.64, 0.45));
            ret.push_back(item("Operator", 0.80, 0.45));
            ret.push_back(item("Store", 0.60, 0.62, [this]{ go(At::STORE); }));
            ret.push_back(item("Recruit", 0.72, 0.62, [this]{ go(At::RECRUIT); }));
            ret.push_back(item("Headhunt", 0.84, 0.62, [this]{ prime_spent += 100; }));
            ret.push_back(item("Missions", 0.62, 0.85, [this]{ go(At::MISSIONS); }));
            ret.push_back(item("Base", 0.76, 0.85, [this]{ go(At::BASE); }));
            ret.push_back(item("Depot", 0.88, 0.85));
            ret.push_back(item("Friends", 0.28, 0.80, [this]{ go(At::FRIENDS); }));
            ret.push_back(item("118/135", 0.60, 0.27));
            break;
        case At::EXIT:
            question(ret, "Are you sure you want to exit?", [this]{ taken_over += 100; }, [this]{ go(At::HOME); });
            break;
        case At::STAGE:
            ret.push_back(item("1-7", 0.7, 0.14));
            ret.push_back(item(QString("%1/135").arg(clock < digit_lost_until && sanity >= 100 ? sanity % 100 : sanity), 0.93, 0.056));
            if (in_a_row > 1){
                ret.push_back(item(QString::number(in_a_row), 0.832, 0.84));
            }
            if (auto_there){
                ret.push_back(item("Auto Deploy", 0.87, 0.84, [this]{
                    auto_on = !auto_on;
                    if (row_with_auto > 1){
                        in_a_row = auto_on ? row_with_auto : 1;
                        cost = auto_on ? cost * row_with_auto : cost / row_with_auto;
                    }
                }, auto_on ? LIGHT : DARK));
            }
            ret.push_back(item("Practice", 0.80, 0.934));
            ret.push_back(item("Start", 0.93, 0.934, [this]{
                if (sanity < cost){
                    go(potions > 0 && !prime_only ? At::SANITY_POTIONS : At::SANITY_PRIME);
                }else{
                    go(At::SQUAD);
                }
            }, BLUE));
            ret.push_back(item(QString("-%1").arg(cost), 0.945, 0.98));
            break;
        case At::SANITY_POTIONS:
        case At::SANITY_PRIME:
            ret.push_back(item("Restore with potions", 0.62, 0.142));
            ret.push_back(item("Restore with Originite Prime", 0.88, 0.142));
            if (at == At::SANITY_POTIONS){
                ret.push_back(item("Expiring", 0.62, 0.3));
                ret.push_back(item("Do you want to consume these potions", 0.7, 0.68));
                ret.push_back(item("for a total of 60 Sanity?", 0.7, 0.72));
            }else{
                ret.push_back(item("Spend 1 Originite Prime to recover 135 Sanity?", 0.7, 0.5));
            }
            //  The round tick, without words.
            ret.push_back(Item{"", QRect(1180, 550, 150, 60), [this]{
                if (deaf > 0){
                    deaf--;
                    return;
                }
                if (at == At::SANITY_PRIME){
                    prime_spent++;
                    sanity += 135;
                }else{
                    potions--;
                    potions_used++;
                    sanity += 60;
                }
                go(At::STAGE);
            }});
            break;
        case At::SQUAD:
            ret.push_back(item("Squad Lineup", 0.2, 0.05));
            if (auto_on){
                ret.push_back(item("Squad is fixed and cannot be changed", 0.5, 0.96));
            }
            ret.push_back(item("MISSION", 0.86, 0.68));
            ret.push_back(item("START", 0.86, 0.75, [this]{
                if (refused){
                    go(At::STAGE);
                    return;
                }
                if (!auto_on){
                    lost_by_hand++;
                }
                sanity -= cost;
                battle_until = clock + 90;
                go(At::BATTLE);
            }));
            break;
        case At::BATTLE:
            if (stands_still){
                ret.push_back(item("Unit Limit: 5", 0.9, 0.7));
                ret.push_back(item("Paused", 0.5, 0.5));
                break;
            }
            if (signed_out && clock >= battle_until - 30){
                go(At::SIGNED_OUT);
                return shows();
            }
            if (auto_errors > 0 && clock >= battle_until - 20){
                auto_errors--;
                sanity += cost;
                go(At::AUTO_ERROR);
                return shows();
            }
            if (strange_question && clock >= battle_until - 30){
                question(ret, "Something that nobody has seen before?", [this]{ taken_over++; }, [this]{ taken_over++; });
                break;
            }
            if (clock >= battle_until){
                battles++;
                go(lost_record ? At::RECORD : At::RESULTS);
                return shows();
            }
            if (only_a_line && clock > battle_until - 40){
                ret.push_back(item("Error has occurred in Auto Deploy - Requesting manual takeover", 0.5, 0.95));
            }
            //  (Not a word for the first half minute.)
            if (clock > battle_until - 60){
                ret.push_back(item("Unit Limit: 5", 0.9, 0.7));
            }
            break;
        case At::RESULTS:
            if (network_error){
                network_error = false;
                go(At::NETWORK);
                return shows();
            }
            ret.push_back(item("OPERATION", 0.13, 0.27));
            ret.push_back(item("COMPLETE", 0.13, 0.34));
            ret.push_back(item("Regular Drops", 0.6, 0.8));
            break;
        case At::NETWORK:
            question(ret, "Network request failed. Error code 5", [this]{ go(flapping ? At::DOWNLOAD : At::RESULTS); }, [this]{ go(At::TITLE); });
            break;
        case At::RECORD:
            question(ret, "Battle record submission failed due to disconnection from the neural network. Error code: 5", [this]{ go(At::STAGE); }, [this]{ go(At::STAGE); });
            break;
        case At::NO_DOWNLOAD:
            question(ret, "Unable to download update. Please check your network and try again. Error code:7", [this]{
                download_fails = false;
                go(At::DOWNLOAD);
            }, [this]{ go(At::TITLE); });
            break;
        case At::CONFIRM_LOST:
            question(ret, "Unstable signal. Connection timeout. Please synchronize again.", [this]{ go(At::RECRUIT); }, [this]{ go(At::TITLE); });
            break;
        case At::CARD:
            ret.push_back(item("Business Card", 0.5, 0.1));
            break;
        case At::DOWNLOAD:
            ret.push_back(item("Downloading update...", 0.5, 0.9));
            if (download_fails){
                go(At::NO_DOWNLOAD);
                return shows();
            }
            if (clock >= download_until){
                go(flapping ? At::NETWORK : At::TITLE);
                download_until = clock + 5;
                return shows();
            }
            break;
        case At::SIGNED_OUT:
            question(ret, "Connection to neural network lost. Please log in again.", [this]{ go(At::TITLE); }, [this]{ go(At::TITLE); });
            break;
        case At::AUTO_ERROR:
            ret.push_back(item("Auto Deploy has made a mistake.", 0.5, 0.35));
            ret.push_back(item("Settle with 2 stars?", 0.5, 0.45));
            ret.push_back(item("Retreat", 0.3, 0.68, [this]{ go(At::ABANDON); }));
            ret.push_back(item("Yes", 0.7, 0.68, [this]{ settled++; }));
            break;
        case At::ABANDON:
            question(ret, "Abandon operation?", [this]{ go(At::FAILED); }, [this]{ go(At::AUTO_ERROR); });
            break;
        case At::FAILED:
            ret.push_back(item("MISSION FAILED", 0.2, 0.4));
            break;
        case At::RECRUIT:
            ret.push_back(item("Recruit", 0.2, 0.05));
            for (int i = 0; i < 4; i++){
                const double x = i % 2 == 0 ? 0.28 : 0.72;
                const double y = i < 2 ? 0.534 : 0.919;
                if (rooms[i] == 0){
                    ret.push_back(item("Recruit Now", x, y - 0.1, [this, i]{
                        slot = i;
                        hours = 1;
                        tag_on.assign(5, false);
                        go(At::TAGS);
                    }));
                }else if (rooms[i] == 1){
                    ret.push_back(item("Expedite", x, y, [this]{ prime_spent++; }));
                }else{
                    ret.push_back(item("Hire", x, y, [this, i]{
                        if (deaf > 0){
                            deaf--;
                            return;
                        }
                        slot = i;
                        go(At::HIRING);
                    }));
                }
            }
            break;
        case At::HIRING:
            ret.push_back(item("SKIP", 0.95, 0.05, [this]{
                rooms[slot] = 0;
                hired++;
                go(At::RECRUIT);
            }));
            break;
        case At::TAGS:{
            if (new_tags_at >= 0 && clock >= new_tags_at){
                new_tags_at = -1;
                next_offer();
            }
            const std::vector<std::string>& tags = offer();
            ret.push_back(item("Recruitment Time", 0.4, 0.12));
            ret.push_back(item(QString("0%1").arg(hours), 0.39, 0.319));
            ret.push_back(item("00", 0.49, 0.319));
            ret.push_back(item("00", 0.59, 0.319));
            ret.push_back(item("Job Tags (Max: 3)", 0.4, 0.45));
            //  The arrow under the hours, without words.
            ret.push_back(Item{"", QRect(800 - 188 - 30, 296 - 20, 60, 40), [this]{ hours = hours == 1 ? 9 : hours - 1; }});
            for (size_t i = 0; i < tags.size(); i++){
                ret.push_back(item(
                    QString::fromStdString(tags[i]), 0.38 + 0.105 * (double)(i % 3), i < 3 ? 0.534 : 0.634,
                    [this, i]{ tag_on[i] = !tag_on[i]; }, tag_on[i] ? BLUE : DARK
                ));
            }
            ret.push_back(item(QString("%1/1").arg(permits), 0.32, 0.935));
            if (refreshes > 0 || new_tags_at >= 0){
                ret.push_back(item("Tap to Refresh", 0.71, 0.57, [this]{ go(At::REFRESH); }));
            }
            ret.push_back(Item{"", QRect(800 + 338 - 100, 582 - 25, 200, 50), [this]{
                if (permits == 0){
                    return;
                }
                permits--;
                std::vector<std::string> on;
                for (size_t i = 0; i < tag_on.size(); i++){
                    if (tag_on[i]){
                        on.push_back(offer()[i]);
                    }
                }
                chosen.push_back(on);
                rooms[slot] = 1;
                next_offer();
                go(offline_at_confirm ? At::CONFIRM_LOST : hours == 9 ? At::RECRUIT : At::RARE_QUESTION);
            }});
            break;
        }
        case At::REFRESH:
            question(ret, "Spend 1 refresh attempt?", [this]{
                refreshes--;
                new_tags_at = clock + refresh_takes;
                go(At::TAGS);
            }, [this]{ go(At::TAGS); });
            break;
        case At::RARE_QUESTION:
            question(ret, "Are you sure you want to continue?", [this]{ taken_over++; }, [this]{ go(At::TAGS); });
            break;
        case At::BASE:
            ret.push_back(item("Overview", 0.1, 0.15));
            ret.push_back(item("NOTIFICATION", 0.93, 0.125, [this]{ go(At::BASE_LIST); }));
            break;
        case At::BASE_LIST:{
            ret.push_back(item("Overview", 0.1, 0.15));
            ret.push_back(item("NOTIFICATION", 0.93, 0.125, [this]{ go(At::BASE); }));
            const char* const ENTRIES[] = {"Trust", "Orders Acquired", "Collectable"};
            if (base_ready > 0){
                ret.push_back(item(ENTRIES[base_ready - 1], 0.15, 0.95, [this]{ base_ready--; }));
            }
            ret.push_back(item("Clues", 0.5, 0.95));
            break;
        }
        case At::LEAVE_BASE:
            question(ret, "Leave the Base?", [this]{ go(At::HOME); }, [this]{ go(At::BASE); });
            break;
        case At::FRIENDS:
            ret.push_back(item("Profile", 0.1, 0.2));
            ret.push_back(item("Friends", 0.1, 0.31, []{}));
            ret.push_back(item("Friend Requests", 0.1, 0.42));
            //  The house of the first friend.
            ret.push_back(Item{"", QRect(800 + 345 - 25, 162 - 25, 50, 50), [this]{ go(new_friends ? At::CARD : At::FRIEND_BASE); }});
            if (new_friends){
                ret.push_back(Item{"", QRect(800 + 446 - 25, 173 - 25, 50, 50), [this]{ go(At::FRIEND_BASE); }});
            }
            break;
        case At::FRIEND_BASE:
            if (visits < 4){
                ret.push_back(item("Visit Next", 0.926, 0.878, [this]{ visits++; }));
            }else{
                ret.push_back(item("Friends Visited Today", 0.5, 0.05));
            }
            break;
        case At::STORE:
            ret.push_back(item("Recommended", 0.1, 0.12, [this]{ go(At::SHOP_QUESTION); }));
            ret.push_back(item("Packs $4.99", 0.5, 0.5, [this]{ go(At::SHOP_QUESTION); }));
            ret.push_back(item("Credit Store", 0.9, 0.12, [this]{ go(At::CREDITS); }));
            break;
        case At::SHOP_QUESTION:
            question(ret, "Are you sure you want to purchase this?", [this]{ prime_spent += 10; }, [this]{ go(At::STORE); });
            break;
        case At::CREDITS:
            ret.push_back(item("Credit Store", 0.9, 0.12));
            ret.push_back(item("Credit Limit", 0.2, 0.2));
            ret.push_back(item(credits_claimed ? "Collected" : "Claim", 0.8, 0.2, [this]{
                if (!credits_claimed){
                    credits_claimed = true;
                    reward = true;
                }
            }));
            break;
        case At::MISSIONS:{
            ret.push_back(item("Daily", 0.45, 0.05, [this]{ week_tab = false; }));
            ret.push_back(item("Weekly", 0.65, 0.05, [this]{ week_tab = true; }));
            int& count = week_tab ? weekly : daily;
            if (count > 0){
                ret.push_back(item("Collect All", 0.8, 0.2, [this, &count]{
                    count--;
                    reward = true;
                }));
            }
            break;
        }
        case At::TERMINAL:
            ret.push_back(item("Main Theme", 0.3, 0.95));
            ret.push_back(item("To the most recent stage", 0.85, 0.8, [this]{ go(At::STAGE); }));
            break;
        }
        return ret;
    }

    virtual void touched_nothing() override{
        if (reward){
            reward = false;
        }else if (at == At::BATTLE){
            taken_over++;
        }else if (at == At::FAILED){
            go(At::STAGE);
        }
    }
    virtual void went_back() override{
        if (reward){
            reward = false;
            return;
        }
        switch (at){
        case At::HOME:
            go(At::EXIT);
            break;
        case At::BATTLE:
            taken_over++;
            break;
        case At::RESULTS:
        case At::SQUAD:
        case At::SANITY_POTIONS:
        case At::SANITY_PRIME:
            go(At::STAGE);
            break;
        case At::TAGS:
            go(At::RECRUIT);
            break;
        case At::BASE:
        case At::BASE_LIST:
            go(At::LEAVE_BASE);
            break;
        case At::CREDITS:
            go(At::STORE);
            break;
        case At::FRIEND_BASE:
            go(At::FRIENDS);
            break;
        case At::TITLE:
        case At::DOWNLOAD:
        case At::AUTO_ERROR:
        case At::FAILED:
            break;
        default:
            go(At::HOME);
            break;
        }
    }
};


class Test_ArknightsRecruit : public UnitTest{
public:
    Test_ArknightsRecruit()
        : UnitTest("AIPlaysAll::Arknights - the tags to recruit with")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Tags = std::vector<std::string>;
        const auto best = [](Tags tags){ return best_recruit_choice(tags); };

        check(recruit_operator_count() > 100 && recruit_tags().size() >= 27, "the operators and the tags are there");
        check(recruit_tag_of("DP–Recovery") == "DP-Recovery" && recruit_tag_of("'Heallng.") == "Healing", "a tag read with a letter wrong");
        check(recruit_tag_of("Supporter") == "Supporter" && recruit_tag_of("Support") == "Support", "two tags that look alike");
        check(recruit_tag_of("DPS") == "DPS" && !recruit_tag_of("Confirm") && !recruit_tag_of("9"), "what is no tag");

        const RecruitChoice top = best({"Top Operator", "Guard", "Melee", "DPS", "Survival"});
        check(top.stars == 6 && std::find(top.tags.begin(), top.tags.end(), "Top Operator") != top.tags.end(), "Top Operator: six stars");
        const RecruitChoice senior = best({"Senior Operator", "Medic", "Ranged", "Healing", "Melee"});
        check(senior.stars == 5 && std::find(senior.tags.begin(), senior.tags.end(), "Senior Operator") != senior.tags.end(), "Senior Operator: five stars");
        check(best({"Specialist", "Guard", "Melee", "DPS", "Healing"}).stars >= 4, "Specialist: four stars");
        const RecruitChoice plain = best({"Guard", "Melee", "Sniper", "Ranged", "Defender"});
        check(plain.stars == 3, "everyday tags: three stars");
        for (const Tags& tags : {Tags{"Support", "Debuff", "Slow", "Shift", "Nuker"}, Tags{"Caster", "Healing", "AoE", "Medic", "DPS"}}){
            const RecruitChoice choice = best(tags);
            check(choice.tags.size() <= 3 && !choice.operators.empty(), "at most three tags, and someone has them");
            for (const std::string& tag : choice.tags){
                check(std::find(tags.begin(), tags.end(), tag) != tags.end(), "only tags that are offered");
            }
        }
        check(best({}).tags.empty() && best({"Nonsense"}).tags.empty(), "nothing to choose from");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_ArknightsPlay : public UnitTest{
public:
    Test_ArknightsPlay()
        : UnitTest("AIPlaysAll::Arknights - played on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const PretendArknights* shown = nullptr;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
                if (shown != nullptr){
                    failures += "  touched: " + shown->touches.mid(std::max<qsizetype>(0, shown->touches.size() - 12)).join(", ").toStdString() + "\n";
                    failures += "  noted: " + shown->notes.mid(std::max<qsizetype>(0, shown->notes.size() - 4)).join(" / ").toStdString() + "\n";
                }
            }
        };
        using At = PretendArknights::At;
        std::map<Event, int> counts;
        PlayOptions options;
        options.happened = [&](Event event){ counts[event]++; };
        const auto stops = [&](const std::function<void()>& what) -> QString{
            try{
                what();
            }catch (const GameStopped& stopped){
                return stopped.why;
            }catch (const PartFailed& failed){
                return failed.why;
            }
            return QString();
        };

        {   //  From the title to the home screen.
            PretendArknights game;
            shown = &game;
            game.at = At::TITLE;
            ArknightsPlayer player(game, options);
            check(stops([&]{ player.start(); }).isEmpty(), "the start ends well");
            check(game.at == At::HOME && game.started == QStringList{PACKAGE}, "the game is started, and its home screen reached");
            check(!game.touches.contains("User Center"), "the account is not touched");
        }
        {   //  The same stage until the Sanity is used up; one result comes back late from the server.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.network_error = true;
            counts.clear();
            ArknightsPlayer player(game, options);
            int won = 0;
            check(stops([&]{ won = player.repeat_stage(StageOptions()); }).isEmpty(), "repeating a stage ends well");
            check(won == 5 && game.battles == 5 && counts[Event::BATTLE_WON] == 5, "30 Sanity is five battles of 6");
            check(game.auto_on && game.lost_by_hand == 0 && game.taken_over == 0, "with Auto Deploy on, and nothing touched in a battle");
            check(game.prime_spent == 0 && game.at == At::STAGE, "and nothing spent");
        }
        {   //  Auto Deploy is on already, and three battles are asked for.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.auto_on = true;
            ArknightsPlayer player(game, options);
            StageOptions three;
            three.times = 3;
            check(player.repeat_stage(three) == 3 && game.auto_on && game.sanity == 12, "three battles");
        }
        {   //  The first digit of the Sanity is not read: at one look, and at every look after the first battle.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.sanity = 111;
            game.cost = 36;
            game.auto_on = true;
            game.digit_lost_until = 1;
            ArknightsPlayer player(game, options);
            check(player.repeat_stage(StageOptions()) == 3 && game.sanity == 3 && !game.touches.contains("(nothing)"), "one wrong look does not end the battles");
            check(game.notes.join(" ").contains("Battle 1: 111 Sanity left"), "and the second look is the one that counts");
            game.sanity = 171;
            StageOptions one;
            one.times = 1;
            check(player.repeat_stage(one) == 1 && game.sanity == 135, "one battle");
            game.sanity = 171;
            game.digit_lost_until = 0;
            int looks = 0;
            options.happened = [&](Event event){
                counts[event]++;
                if (event == Event::BATTLE_WON && ++looks == 1){
                    game.digit_lost_until = game.clock + 10000;
                }
            };
            ArknightsPlayer second(game, options);
            check(second.repeat_stage(StageOptions()) == 4 && game.sanity == 27, "a digit that is never read does not end them");
            check(game.prime_spent == 0 && game.potions_used == 0, "and nothing is spent");
            options.happened = [&](Event event){ counts[event]++; };
        }
        {   //  The game plays three battles a start, and there is Sanity for one more.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.auto_on = true;
            game.in_a_row = 3;
            game.cost = 18;
            ArknightsPlayer player(game, options);
            check(player.repeat_stage(StageOptions()) == 1 && game.sanity == 12 && game.notes.join(" ").contains("set to 3 battles a start"), "says why Sanity is left");
            //  A potion may be used, but there is none: the game's own window ends it.
            game.notes.clear();
            StageOptions one;
            one.potions = 1;
            check(player.repeat_stage(one) == 0 && game.prime_spent == 0 && game.notes.join(" ").contains("set to 3 battles a start"), "and after the window to restore it too");
        }
        {   //  Three battles a start, which the page only says (and takes) once Auto Deploy is on.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.row_with_auto = 3;
            game.sanity = 45;
            ArknightsPlayer player(game, options);
            check(player.repeat_stage(StageOptions()) == 2 && game.sanity == 9 && game.lost_by_hand == 0, "two starts of three battles");
            check(game.notes.join(" ").contains("used up (9 left, the stage takes 18)") && game.notes.join(" ").contains("set to 3 battles a start"), "with the Sanity of all of them");
        }
        {   //  One potion may be used.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.sanity = 4;
            game.cost = 36;
            game.potions = 3;
            ArknightsPlayer player(game, options);
            StageOptions one;
            one.potions = 1;
            check(player.repeat_stage(one) == 1 && game.potions_used == 1 && game.prime_spent == 0, "one potion, one battle");
        }
        {   //  Potions may be used, but there are none: the window opens on Originite Prime.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.sanity = 0;
            ArknightsPlayer player(game, options);
            StageOptions many;
            many.potions = 10;
            check(player.repeat_stage(many) == 0 && game.prime_spent == 0 && game.at == At::STAGE, "Originite Prime is never spent");
        }
        {   //  A stage without Auto Deploy, and no stage at all.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.auto_there = false;
            ArknightsPlayer player(game, options);
            check(stops([&]{ player.repeat_stage(StageOptions()); }).contains("Auto Deploy") && game.battles == 0, "no Auto Deploy: not started");
            game.at = At::HOME;
            check(stops([&]{ player.repeat_stage(StageOptions()); }).contains("Open the page of the stage"), "the home screen is no stage");
        }
        {   //  What ends the battles, or does not.
            const auto fights = [&](const std::string& what, const QString& says, int won, const std::function<void(PretendArknights&)>& set){
                PretendArknights game;
                shown = &game;
                game.at = At::STAGE;
                game.auto_on = true;
                set(game);
                counts.clear();
                ArknightsPlayer player(game, options);
                StageOptions two;
                two.times = 2;
                two.seconds_a_battle = 900;
                const QString why = stops([&]{ player.repeat_stage(two); });
                check((says.isEmpty() ? why.isEmpty() : why.contains(says)) && counts[Event::BATTLE_WON] == won, what + ": " + why.toStdString());
                check(game.settled == 0 && game.prime_spent == 0 && game.taken_over == 0, what + ": and nothing else is touched");
                shown = nullptr;
            };
            fights("a battle that stands still", "does not end", 0, [](PretendArknights& game){ game.stands_still = true; });
            fights("a lost connection in a battle", "left the battle", 0, [](PretendArknights& game){ game.signed_out = true; });
            fights("a start that the game refuses", "does not start", 0, [](PretendArknights& game){ game.refused = true; });
            fights("one mistake of Auto Deploy", "", 2, [](PretendArknights& game){ game.auto_errors = 1; });
            check(counts[Event::BATTLE_LOST] == 1, "is one battle that was left");
            fights("a record that does not reach the server", "without a result (0 were won)", 0, [](PretendArknights& game){ game.lost_record = true; });
            fights("a question that nobody knows", "does not know", 0, [](PretendArknights& game){ game.strange_question = true; });
            fights("a line about Auto Deploy in battles that are won", "", 2, [](PretendArknights& game){ game.only_a_line = true; });
            check(counts[Event::BATTLE_LOST] == 0, "loses none");
            fights("three mistakes of Auto Deploy", "wrong three times", 0, [](PretendArknights& game){ game.auto_errors = 3; });
            check(counts[Event::BATTLE_LOST] == 3, "are three");
        }
        {   //  Three mistakes of Auto Deploy in the daily round: the missions are collected all the same.
            PretendArknights game;
            shown = &game;
            game.auto_errors = 3;
            ArknightsPlayer player(game, options);
            RoundOptions round;
            round.base = round.friends = round.credits = round.recruit = false;
            round.stage = true;
            QStringList missed;
            check(stops([&]{ player.daily_round(round, missed); }).isEmpty() && missed == QStringList{"The most recent stage"}, "only the stage is missed: " + missed.join(", ").toStdString());
            check(game.daily == 0 && game.weekly == 0 && game.at == At::HOME && game.settled == 0, "and the missions are collected");
            game.at = At::AUTO_ERROR;
            check(stops([&]{ player.go_home(); }).isEmpty() && game.at == At::HOME && game.settled == 0, "home from an error of Auto Deploy");
        }
        {   //  A touch on a potion that does not arrive.
            PretendArknights game;
            shown = &game;
            game.at = At::STAGE;
            game.sanity = 4;
            game.cost = 36;
            game.potions = 3;
            game.deaf = 1;
            counts.clear();
            ArknightsPlayer player(game, options);
            StageOptions one;
            one.potions = 1;
            check(player.repeat_stage(one) == 1 && game.potions_used == 1 && counts[Event::POTION] == 1, "is not a potion that was taken");
        }
        {   //  Hire that does not hear the first touch, and a connection that is lost at the Confirm.
            PretendArknights game;
            shown = &game;
            game.at = At::RECRUIT;
            game.deaf = 1;
            game.offline_at_confirm = true;
            game.offers.assign(6, {"Specialist", "Guard", "Melee", "DPS", "Healing"});
            counts.clear();
            ArknightsPlayer player(game, options);
            int started = 0;
            const QString why = stops([&]{ started = player.recruit(RecruitOptions()); });
            check(why.isEmpty() && game.hired == 1 && counts[Event::HIRED] == 1 && started == 3 && game.chosen.size() == 3, "one is hired, and three are started: " + why.toStdString());
        }
        {   //  The list of friends with the house in its new place.
            PretendArknights game;
            shown = &game;
            game.new_friends = true;
            ArknightsPlayer player(game, options);
            RoundOptions round;
            round.base = round.credits = round.recruit = round.missions = false;
            QStringList missed;
            player.daily_round(round, missed);
            check(missed.isEmpty() && game.visits == 4, "the Base of a friend, also in the newer list");
        }
        {   //  A download of twenty minutes before the title, and one that fails again and again.
            PretendArknights game;
            shown = &game;
            game.at = At::DOWNLOAD;
            game.download_until = 1200;
            game.download_fails = true;
            ArknightsPlayer player(game, options);
            check(stops([&]{ player.start(); }).isEmpty() && game.at == At::HOME, "a long download is waited for");
            game.at = At::DOWNLOAD;
            game.flapping = true;
            check(stops([&]{ player.go_home(); }).contains("keeps showing windows"), "one that fails for ever is not");
        }
        {   //  New tags that come late, and no permits.
            PretendArknights game;
            shown = &game;
            game.at = At::RECRUIT;
            game.refresh_takes = 9;
            game.offers = {
                {"Guard", "Melee", "Sniper", "Ranged", "Defender"},
                {"Top Operator", "Guard", "Melee", "DPS", "Survival"},
            };
            ArknightsPlayer player(game, options);
            RecruitOptions one;
            one.most = 1;
            const QString why = stops([&]{ player.recruit(one); });
            check(why.isEmpty() && game.kept.contains("a rare tag"), "new tags are read again, also when they come late: " + why.toStdString());
            for (const std::vector<std::string>& tags : game.chosen){
                check(std::find(tags.begin(), tags.end(), "Top Operator") == tags.end(), "and a rare one among them is left alone");
            }

            PretendArknights poor;
            shown = &poor;
            poor.at = At::RECRUIT;
            poor.permits = 0;
            poor.offers.assign(6, {"Specialist", "Guard", "Melee", "DPS", "Healing"});
            ArknightsPlayer other(poor, options);
            int started = -1;
            check(stops([&]{ started = other.recruit(RecruitOptions()); }).isEmpty() && started == 0 && poor.at == At::RECRUIT, "no permits: nothing is started, and nothing went wrong");
        }
        {   //  Recruit: one is done, a rare tag is left alone, the others are started.
            PretendArknights game;
            shown = &game;
            game.at = At::RECRUIT;
            game.offers = {
                {"Top Operator", "Guard", "Melee", "DPS", "Survival"},
                {"Guard", "Melee", "Sniper", "Ranged", "Defender"},
                {"Specialist", "Guard", "Melee", "DPS", "Healing"},
                {"Guard", "Melee", "Sniper", "Ranged", "Defender"},
            };
            counts.clear();
            ArknightsPlayer player(game, options);
            int started = 0;
            //  (The slot with the rare tag stays open: the made-up game gives the next offer to the next slot.)
            const QString why = stops([&]{ started = player.recruit(RecruitOptions()); });
            check(why.isEmpty() && game.hired == 1 && counts[Event::HIRED] == 1, "the one that is done is hired: " + why.toStdString());
            check(started == 0 && game.chosen.empty() && game.kept.contains("a rare tag"), "a rare tag is left for the player");

            game.offers.erase(game.offers.begin());
            started = player.recruit(RecruitOptions());
            check(started == 2 || started == 3, "the other ones are started");
            check(game.refreshes == 0, "tags that do not help are refreshed");
            check(!game.chosen.empty() && game.chosen[0].size() <= 3 && !game.chosen[0].empty(), "with tags that help");
            check(game.prime_spent == 0 && game.taken_over == 0, "at nine hours, and nothing is hurried with a plan");
        }
        {   //  The daily round, from the home screen.
            PretendArknights game;
            shown = &game;
            game.offers.assign(6, {"Specialist", "Guard", "Melee", "DPS", "Healing"});
            counts.clear();
            ArknightsPlayer player(game, options);
            RoundOptions round;
            round.stage = true;
            QStringList missed;
            check(stops([&]{ player.daily_round(round, missed); }).isEmpty(), "the round ends well");
            check(missed.isEmpty(), "with nothing missed: " + missed.join(", ").toStdString());
            check(game.base_ready == 0 && game.visits == 4 && game.credits_claimed, "the Base, the friends and the credits");
            check(game.battles == 5 && game.daily == 0 && game.weekly == 0, "the stage and the missions");
            check(game.chosen.size() == 3 && game.hired == 1, "the recruitments");
            check(game.prime_spent == 0 && game.taken_over == 0 && game.at == At::HOME, "nothing spent, and back on the home screen");
        }
        {   //  A question that costs something.
            PretendArknights game;
            shown = &game;
            ArknightsPlayer player(game, options);
            for (bool with_words : {false, true}){
                game.with_words = with_words;
                game.at = At::SHOP_QUESTION;
                player.look();
                check(game.prime_spent == 0 && game.at != At::SHOP_QUESTION, "a purchase is answered with no");
                game.at = At::NETWORK;
                player.look();
                check(game.at == At::RESULTS, "a lost connection with yes");
            }
        }

        //  The words where they are misleading.
        const auto line = [](const QString& text, int x, int y){
            TextLine ret;
            ret.text = text;
            ret.box = QRect(x, y, (int)text.size() * 14, 30);
            return ret;
        };
        const auto screen = [&](std::vector<TextLine> lines){ return Screen(QImage(1600, 720, QImage::Format_RGB32), std::move(lines)); };
        check(place_of(screen({line("Home", 200, 60), line("Archives", 300, 60), line("Squads", 400, 60), line("Store", 500, 60), line("Recruit", 600, 60), line("Terminal", 700, 60), line("Base", 800, 60)})) == Place::QUICK_MENU, "the menu at the top is not the home screen");
        check(!potions_are_open(screen({line("Restore with potions", 900, 90), line("Restore with Originite Prime", 1200, 90)})), "a window that says nothing about potions is not agreed to");
        check(recruit_hours(screen({line("09 : 00 : 00", 600, 215)})) == 9 && recruit_hours(screen({line("O1", 590, 215), line("00", 780, 215)})) == 1, "the hours, in one line and in three");
        check(sanity_left(screen({line("7/210", 1480, 30)})) == 7 && !sanity_left(screen({line("3/8", 1480, 30)})), "the Sanity");
        check(sanity_cost(screen({line("-36", 1500, 690)})) == 36 && !sanity_cost(screen({line("Start", 1450, 680)})), "and what a stage takes");
        check(battles_a_start(screen({line("6", 1325, 590), line("Auto Deploy", 1420, 590)})) == 6 && battles_a_start(screen({line("x 10", 1300, 590), line("Auto Deploy", 1420, 590)})) == 10, "how many battles a start plays");
        check(battles_a_start(screen({line("EG-4", 1230, 575), line("6", 1325, 590), line("Auto Deploy", 1420, 590)})) == 6, "not the name of a stage on the map");
        check(sanity_cost(screen({line("-1", 1350, 688), line("-6", 1500, 690)})) == 6, "not the price of Practice");
        check(battles_a_start(screen({line("Story", 1240, 590), line("Auto Deploy", 1420, 590)})) == 1 && battles_a_start(screen({line("6", 1325, 590)})) == 1, "and one when it does not say");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_Arknights(UnitTestDatabase& database){
    database.add<Test_ArknightsRecruit>();
    database.add<Test_ArknightsPlay>();
    add_tests_ArknightsWorkshop(database);
    add_tests_ArknightsStrategies(database);
    add_tests_ArknightsOperators(database);
}


}
}
}

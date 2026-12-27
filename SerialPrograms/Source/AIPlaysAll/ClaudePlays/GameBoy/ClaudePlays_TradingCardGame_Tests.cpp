/*  AIPlaysAll AI Plays: Pokemon Trading Card Game in an emulator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  No game is needed: a small imitation of the game with cards, people and
 *  rooms made up here, whose numbers are where the game and its cartridge keep
 *  them. It is written on its own, not with the code it tests.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_TradingCardGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace TradingCardGame;

struct Checks{
    std::string failures;

    void check(bool good, const std::string& what){
        if (!good && failures.size() < 3000){
            failures += what + ". ";
        }
    }
    UnitTestResult result() const{
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};
bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}
PlayCall call_of(const std::string& name, const std::string& input = "{}"){
    PlayCall call;
    call.name = name;
    call.input = input;
    return call;
}
CartridgeHeader card_header(){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = "POKECARD";
    header.code = "AXQE";
    header.destination = 1;
    return header;
}

//  The made-up cards. The energies have the game's own numbers.
const int GRASS = 1;
const int FIRE = 2;
const int DOUBLE = 7;
const int FLAMELET = 8;
const int FLAMERON = 9;
const int LEAFKIN = 10;
const int OLD_MAP = 11;
const int STONEY = 12;

//  A cartridge with a few cards, texts and people.
class SmallCartridge{
public:
    explicit SmallCartridge(MadeUpBus& memory) : m_memory(memory), m_pointers(229 * 2, 0){
        const uint8_t types[7] = {0x09, 0x08, 0x0b, 0x0a, 0x0c, 0x0d, 0x0e};
        const char* const names[7] = {
            "Grass Energy", "Fire Energy", "Water Energy", "Lightning Energy", "Fighting Energy", "Psychic Energy", "Double Colorless Energy"
        };
        text("");
        for (int number = 0; number < 7; number++){
            std::vector<uint8_t> card(14, 0);
            card[0] = types[number];
            word(card, 3, text(names[number]));
            add(number + 1, card);
        }
        const int flamelet = text("Flamelet");
        const int leafkin = text("Leafkin");
        const int stoney = text("Stoney");
        std::vector<uint8_t> card = pokemon(0, flamelet, 50, 0, 0, 0x10, 0, 1);
        attack(card, 0, {0x10, 0, 0, 0}, "Spark", "", 10, 0);
        add(FLAMELET, card);
        card = pokemon(0, text("Flameron"), 90, 1, flamelet, 0x10, 0, 2);
        attack(card, 0, {0, 0, 0, 0}, "Warm Coat", "Once a turn, heal 10.", 0, 4);
        attack(card, 1, {0x20, 0, 0, 0x10}, "Blaze", "Flip a coin.", 50, 0);
        add(FLAMERON, card);
        card = pokemon(1, leafkin, 40, 0, 0, 0x80, 0x08, 1);
        attack(card, 0, {0x01, 0, 0, 0}, "Vine", "", 20, 0);
        attack(card, 1, {0x01, 0, 0, 0x20}, "Many Leaves", "Flip 3 coins. 10 for each heads.", 10, 3);
        add(LEAFKIN, card);
        card = pokemon(4, stoney, 60, 0, 0, 0x40, 0x04, 3);
        attack(card, 0, {0, 0, 0x10, 0x10}, "Roll", "", 30, 0);
        add(STONEY, card);
        card.assign(14, 0);
        card[0] = 0x10;
        word(card, 3, text("Old Map"));
        word(card, 0x0a, text("Look at 5 cards,\ntake 1."));
        add(OLD_MAP, card);
        m_memory.set_bank(0x0c, 0x4c5c, m_pointers);
        //  Two people, their names in the texts.
        std::vector<uint8_t> pointers(0x60 * 2, 0);
        const int people[2] = {text("Dr. Test"), text("Pip")};
        for (int number = 0; number < 2; number++){
            const int at = 0x6000 + number * 16;
            std::vector<uint8_t> facts(16, 0);
            word(facts, 7, people[number]);
            m_memory.set_bank(4, (uint16_t)at, facts);
            word(pointers, (size_t)(number + 1) * 2, at);
        }
        m_memory.set_bank(4, 0x58f5, pointers);
        rival = text("Pip");
        m_memory.set_bank(0x0d, 0x4000, m_offsets);
        m_memory.set_bank(0x0e, 0x4000, m_letters);
    }
    int rival = 0;

private:
    MadeUpBus& m_memory;
    std::vector<uint8_t> m_pointers;
    std::vector<uint8_t> m_offsets;
    std::vector<uint8_t> m_letters;
    int m_next = 0x5000;

    static void word(std::vector<uint8_t>& bytes, size_t at, int value){
        bytes[at] = (uint8_t)value;
        bytes[at + 1] = (uint8_t)(value >> 8);
    }
    int text(const std::string& words){
        const int offset = 0x4000 + (int)m_letters.size();
        m_offsets.push_back((uint8_t)offset);
        m_offsets.push_back((uint8_t)(offset >> 8));
        m_offsets.push_back((uint8_t)(offset >> 16));
        m_letters.push_back(0x06);
        m_letters.insert(m_letters.end(), words.begin(), words.end());
        m_letters.push_back(0);
        return (int)m_offsets.size() / 3 - 1;
    }
    void add(int id, const std::vector<uint8_t>& card){
        m_memory.set_bank(0x0c, (uint16_t)m_next, card);
        word(m_pointers, (size_t)id * 2, m_next);
        m_next += 0x50;
    }
    static std::vector<uint8_t> pokemon(int color, int name, int hp, int stage, int before, int weakness, int resistance, int retreat){
        std::vector<uint8_t> card(0x41, 0);
        card[0] = (uint8_t)color;
        word(card, 3, name);
        card[8] = (uint8_t)hp;
        card[9] = (uint8_t)stage;
        word(card, 0x0a, before);
        card[0x32] = (uint8_t)retreat;
        card[0x33] = (uint8_t)weakness;
        card[0x34] = (uint8_t)resistance;
        card[0x39] = 12;
        return card;
    }
    void attack(
        std::vector<uint8_t>& card, size_t number, const std::vector<uint8_t>& cost, const std::string& name, const std::string& words,
        int damage, int kind
    ){
        const size_t at = number == 0 ? 0x0c : 0x1f;
        std::copy(cost.begin(), cost.end(), card.begin() + (std::ptrdiff_t)at);
        word(card, at + 4, text(name));
        word(card, at + 6, words.empty() ? 0 : text(words));
        card[at + 10] = (uint8_t)damage;
        card[at + 11] = (uint8_t)kind;
    }
};


class CardConsole : public PlayConsole{
public:
    MadeUpBus memory;
    int frames = 0;
    std::vector<std::string> pressed;

    int get(int address){ return memory.read8((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }

    //  One frame: "keys" that are down, "fresh" went down now.
    virtual void frame(const std::vector<std::string>& keys, const std::vector<std::string>& fresh) = 0;
    static bool has(const std::vector<std::string>& keys, const std::string& key){
        return std::find(keys.begin(), keys.end(), key) != keys.end();
    }

    virtual const PadLayout& layout() const override{ return game_boy_layout(); }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        const int count = (int)std::llround((double)duration.count() / 16.7427);
        for (int one = 0; one < count; one++){
            std::vector<std::string> fresh;
            for (const std::string& key : input.buttons){
                if (!has(m_last, key)){
                    fresh.push_back(key);
                    pressed.push_back(key);
                }
            }
            m_last = input.buttons;
            frames++;
            frame(m_last, fresh);
        }
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        PadInput input;
        input.buttons = {button};
        hold(input, duration);
    }
    virtual void wait(std::chrono::milliseconds duration) override{ hold(PadInput(), duration); }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        ImageRGB32 picture(160, 144);
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }
    virtual void settle() override{}
    virtual GameBus* bus() override{ return &memory; }
    virtual bool stand_still() override{ return true; }

private:
    std::vector<std::string> m_last;
};


//  A duel by the rules that the tools need: the menus, one energy a turn,
//  damage with weakness, prizes, a rival that hits.
class SmallDuel : public CardConsole{
public:
    enum class Open{ MAIN, HAND, CARD, FIELD, ATTACKS, ENERGY, YES_NO, PRIZE, NEXT, PICTURE };

    SmallCartridge cartridge;
    Open open = Open::MAIN;
    //  Texts that wait for a button before "after" opens.
    int texts = 0;
    int busy = 0;
    //  How many times longer it is busy.
    int slow = 1;
    std::function<void()> after;
    int rival_damage = 10;
    bool asks_after_attack = false;
    int answered = -1;
    int prizes_taken = 0;

    SmallDuel() : cartridge(memory){
        std::vector<uint8_t> deck(60, FIRE);
        const uint8_t first[10] = {FLAMELET, FLAMELET, FLAMERON, OLD_MAP, FIRE, FIRE, FIRE, DOUBLE, STONEY, LEAFKIN};
        std::copy(first, first + 10, deck.begin());
        memory.set(0xc400, deck);
        std::vector<uint8_t> other(60, GRASS);
        other[0] = LEAFKIN;
        other[1] = LEAFKIN;
        memory.set(0xc480, other);
        for (const int page : {0xc200, 0xc300}){
            memory.set((uint32_t)page, std::vector<uint8_t>(0x100, 0));
            for (int place = 0; place < 7; place++){
                set(page + 0xbb + place, 0xff);
            }
            set(page + 0xec, 0x3f);
            set(page + 0xba, 20);
        }
        set(0xc3f1, 0x85);
        set(0xc3ee, 5);
        set(0xc2ef, 0);
        set(0xc3ef, 0);
        put(0xc200, 0, 0, 50);
        put(0xc200, 1, 1, 50);
        put(0xc300, 0, 0, 40);
        put(0xc300, 1, 1, 40);
        set(0xc300 + 5, 0x10);
        for (const int index : {2, 3, 4, 5, 7, 8}){
            set(0xc200 + index, 1);
        }
        set(0xc200 + 6, 0x10);
        set(0xc2ee, 6);
        set(0xcc05, 0xc2);
        set(0xff97, 0xc2);
        set(0xcc06, 2);
        set(0xcc08, 6);
        set(0xd0b5, 1);
        set(0xcc16, cartridge.rival);
        show(Open::MAIN);
    }
    //  A Pokemon on a place of the field.
    void put(int page, int place, int index, int hp){
        set(page + index, 0x10 + place);
        set(page + 0xbb + place, index);
        set(page + 0xc8 + place, hp);
        set(page + 0xc2 + place, 0x80);
        set(page + 0xef, std::max(get(page + 0xef), place + 1));
    }
    std::vector<int> cards_at(int page, int where){
        std::vector<int> ret;
        for (int index = 0; index < 60; index++){
            if ((get(page + index) & 0x3f) == where){
                ret.push_back(index);
            }
        }
        return ret;
    }

    void menu(int x, int y, int apart, int count, int function){
        const int bytes[9] = {0, x, y, apart, count, 0x0f, 0, function & 0xff, function >> 8};
        for (int at = 0; at < 9; at++){
            set(0xcd10 + at, bytes[at]);
        }
    }
    void card_list(const std::vector<int>& cards){
        menu(1, 3, 1, 5, 0x283f);
        set(0xcd19, 0);
        set(0xcd1b, (int)cards.size());
        set(0xcd1d, 0x19);
        set(0xcd1e, 0x57);
        for (size_t at = 0; at < cards.size(); at++){
            set(0xc510 + (int)at, cards[at]);
        }
        set(0xc510 + (int)cards.size(), 0xff);
    }
    void show(Open what){
        open = what;
        switch (what){
        case Open::MAIN:
            set(0xcac2, 1);
            set(0xcd10, get(0xcbc6));
            break;
        case Open::HAND: card_list(cards_at(0xc200, 1)); set(0xcac2, 8); break;
        case Open::CARD: menu(1, 14, 2, 2, 0); break;
        case Open::FIELD: menu(0, 0, 3, get(0xc2ef), 0x60ce); set(0xcac2, 2); break;
        case Open::ATTACKS:{
            const int id = get(0xc400 + get(0xc2bb));
            menu(1, 13, 2, id == LEAFKIN ? 2 : 1, 0);
            set(0xc510, get(0xc2bb));
            set(0xc511, id == FLAMERON ? 1 : 0);
            set(0xc512, id == LEAFKIN ? get(0xc2bb) : 0xff);
            set(0xc513, 1);
            break;
        }
        case Open::ENERGY: card_list(cards_at(0xc200, 0x10)); break;
        case Open::YES_NO: menu(6, 16, 0, 1, 0x60ce); break;
        case Open::PRIZE: break;
        case Open::NEXT: menu(0, 3, 3, get(0xc2ef) - 1, 0x60ce); set(0xcac2, 2); break;
        case Open::PICTURE: break;
        }
    }
    void say(int count, std::function<void()> then){
        texts = count;
        set(0xcd10, 0);
        set(0xcd11, 18);
        set(0xcd12, 17);
        set(0xcd13, 0);
        set(0xcd14, 1);
        after = std::move(then);
        busy = 20;
    }

    void hit(int page, int damage){
        const int other = page == 0xc200 ? 0xc300 : 0xc200;
        const int left = std::max(0, get(page + 0xc8) - damage);
        set(page + 0xc8, left);
        if (left > 0){
            return;
        }
        for (const int index : cards_at(page, 0x10)){
            set(page + index, 2);
        }
        set(page + 0xbb, 0xff);
        if (page == 0xc300){
            //  The rival sends its next one by itself; the player takes a prize.
            send(0xc300, 1);
        }else{
            set(other + 0xec, get(other + 0xec) >> 1);
        }
    }
    void send(int page, int place){
        const int index = get(page + 0xbb + place);
        const int hp = get(page + 0xc8 + place);
        const int old = get(page + 0xbb);
        const int old_hp = get(page + 0xc8);
        for (int card = 0; card < 60; card++){
            const int where = get(page + card);
            if (where == 0x10 + place){
                set(page + card, 0x10);
            }else if (where == 0x10){
                set(page + card, 0x10 + place);
            }
        }
        set(page + 0xbb, index);
        set(page + 0xc8, hp);
        set(page + 0xbb + place, old);
        set(page + 0xc8 + place, old_hp);
        if (old == 0xff){
            set(page + 0xef, get(page + 0xef) - 1);
        }
    }
    void rival_turn(){
        set(0xcc05, 0xc3);
        set(0xff97, 0xc3);
        set(0xcc06, get(0xcc06) + 1);
        busy = 150;
        say(2, [this]{
            hit(0xc200, rival_damage);
            if (get(0xc2bb) == 0xff){
                say(1, [this]{ show(Open::NEXT); });
            }else{
                own_turn();
            }
        });
        busy = 150;
    }
    void own_turn(){
        say(1, [this]{
            set(0xcc05, 0xc2);
            set(0xff97, 0xc2);
            set(0xcc06, get(0xcc06) + 1);
            set(0xcc0b, 0);
            for (int place = 0; place < 6; place++){
                set(0xc2c2 + place, 0x80);
            }
            show(Open::MAIN);
        });
    }
    void attack(){
        const int id = get(0xc400 + get(0xc2bb));
        say(2, [this, id]{
            const auto rest = [this, id]{
                const int prizes = (int)cards_at(0xc300, 2).size();
                hit(0xc300, id == FLAMERON ? 100 : 20);
                if ((int)cards_at(0xc300, 2).size() > prizes){
                    say(1, [this]{ show(Open::PRIZE); });
                }else{
                    say(1, [this]{ rival_turn(); });
                }
            };
            if (asks_after_attack){
                show(Open::YES_NO);
                after = rest;
            }else{
                rest();
            }
        });
    }

    virtual void frame(const std::vector<std::string>& keys, const std::vector<std::string>& fresh) override{
        const bool a = has(fresh, "A");
        const bool b = has(fresh, "B");
        if (busy > 0){
            busy -= frames % slow == 0 ? 1 : 0;
            return;
        }
        if (texts > 0){
            if (a || b){
                texts--;
                busy = 10;
                if (texts == 0){
                    const std::function<void()> then = after;
                    then();
                }
            }
            return;
        }
        const int move = has(fresh, "DOWN") ? 1 : has(fresh, "UP") ? -1 : 0;
        switch (open){
        case Open::MAIN:{
            int item = get(0xcbc6);
            item = move != 0 ? item ^ 1 : has(fresh, "RIGHT") ? (item + 2 < 6 ? item + 2 : item & 1) : has(fresh, "LEFT") ?
                (item >= 2 ? item - 2 : (item & 1) + 4) : item;
            set(0xcbc6, item);
            set(0xcd10, item);
            if (has(keys, "B") && move != 0){
                show(Open::PICTURE);
            }else if (a){
                if (item == 0){
                    busy = 25;
                    show(Open::HAND);
                }else if (item == 1){
                    show(Open::ATTACKS);
                }else if (item == 4){
                    show(Open::ENERGY);
                }else if (item == 5){
                    say(1, [this]{ rival_turn(); });
                }else{
                    show(Open::PICTURE);
                }
            }
            return;
        }
        case Open::HAND:
        case Open::ENERGY:{
            const int count = get(0xcd1b);
            int item = get(0xcd10);
            int scrolled = get(0xcd19);
            if (move > 0 && scrolled + item + 1 < count){
                (item == 4 ? scrolled : item)++;
            }else if (move < 0 && scrolled + item > 0){
                (item == 0 ? scrolled : item)--;
            }
            busy = move != 0 ? 4 : 0;
            set(0xcd10, item);
            set(0xcd19, scrolled);
            if (b){
                show(Open::MAIN);
            }else if (a && open == Open::HAND){
                m_card = get(0xc510 + scrolled + item);
                show(Open::CARD);
            }else if (a){
                //  Energy or not is not looked at: only the made-up fire ones
                //  lie on a Pokemon here, and the Pokemon itself is the first.
                const int card = get(0xc510 + scrolled + item);
                const int id = get(0xc400 + card);
                if (id == FIRE){
                    set(0xc200 + card, 2);
                    say(1, [this]{ show(Open::NEXT); m_retreat = true; });
                }else{
                    set(0xcd10, item + 1);
                }
            }
            return;
        }
        case Open::CARD:
            set(0xcd10, move != 0 ? get(0xcd10) ^ 1 : get(0xcd10));
            if (b){
                show(Open::HAND);
            }else if (a && get(0xcd10) == 0){
                play();
            }
            return;
        case Open::FIELD:
        case Open::NEXT:{
            const int count = get(0xcd14);
            set(0xcd10, (get(0xcd10) + move + count) % count);
            if (b && open == Open::FIELD){
                show(Open::HAND);
            }else if (a && open == Open::FIELD){
                put_on(get(0xcd10));
            }else if (a){
                const bool lost = !m_retreat;
                m_retreat = false;
                send(0xc200, get(0xcd10) + 1);
                if (lost){
                    own_turn();
                }else{
                    say(1, [this]{ show(Open::MAIN); });
                }
            }
            return;
        }
        case Open::ATTACKS:
            set(0xcd10, move != 0 ? (get(0xcd10) + 1) % get(0xcd14) : get(0xcd10));
            if (b){
                show(Open::MAIN);
            }else if (a){
                attack();
            }
            return;
        case Open::YES_NO:
            if (has(fresh, "LEFT") || has(fresh, "RIGHT")){
                set(0xcd10, get(0xcd10) ^ 1);
                set(0xcd11, 6 + 4 * get(0xcd10));
            }
            if (a){
                answered = get(0xcd10);
                const std::function<void()> then = after;
                then();
            }
            return;
        case Open::PRIZE:
            if (a){
                prizes_taken++;
                set(0xc2ec, get(0xc2ec) >> 1);
                say(1, [this]{ rival_turn(); });
            }
            return;
        case Open::PICTURE:
            if (b){
                show(Open::MAIN);
            }
            return;
        }
    }

private:
    int m_card = 0;
    bool m_retreat = false;

    void play(){
        const int id = get(0xc400 + m_card);
        if (id == FLAMELET || id == LEAFKIN || id == STONEY){
            const int place = get(0xc2ef);
            put(0xc200, place, m_card, id == STONEY ? 60 : 50);
            set(0xc2c2 + place, 0);
            say(1, [this]{ show(Open::HAND); });
        }else if (id == OLD_MAP){
            set(0xc200 + m_card, 2);
            say(1, [this]{ show(Open::MAIN); });
        }else{
            show(Open::FIELD);
        }
        set(0xc2ee, (int)cards_at(0xc200, 1).size());
    }
    void put_on(int place){
        set(0xc200 + m_card, 0x10 + place);
        if (get(0xc400 + m_card) == FLAMERON){
            set(0xc2bb + place, m_card);
            set(0xc2c8 + place, 90);
        }else{
            set(0xcc0b, 1);
        }
        set(0xc2ee, (int)cards_at(0xc200, 1).size());
        say(1, [this]{ show(Open::MAIN); });
    }
};


//  A room, the world map and its cursor.
class SmallWorld : public CardConsole{
public:
    SmallCartridge cartridge;

    SmallWorld() : cartridge(memory){
        //  Two doors beside each other lead out of the first room.
        std::vector<uint8_t> pointers(0x22 * 2, 0);
        for (size_t map = 1; map < 0x22; map++){
            pointers[map * 2] = 0x00;
            pointers[map * 2 + 1] = 0x60;
        }
        memory.set_bank(7, 0x4099, pointers);
        memory.set_bank(7, 0x6000, {14, 30, 0, 0, 0, 16, 30, 0, 0, 0, 0, 0, 0, 0, 0});
        std::vector<uint8_t> ground(0x100, 0x80);
        for (int y = 2; y < 16; y++){
            for (int x = 2; x < 14; x++){
                ground[(size_t)(y * 16 + x)] = 0;
            }
        }
        for (int x = 2; x < 12; x++){
            ground[(size_t)(8 * 16 + x)] = 0x40;
        }
        for (int x = 0; x < 16; x++){
            ground[(size_t)(15 * 16 + x)] = x == 7 || x == 8 ? 0 : 0x80;
        }
        memory.set(0xd133, ground);
        memory.set(0xd34a, std::vector<uint8_t>(96, 0));
        const uint8_t people[2][5] = {{1, 5, 8, 8, 2}, {2, 5, 20, 12, 3}};
        for (int number = 0; number < 2; number++){
            for (int at = 0; at < 5; at++){
                set(0xd34a + number * 12 + at, people[number][at]);
            }
        }
        set(0xd32e, 1);
        set(0xd32f, 1);
        set(0xd330, 14);
        set(0xd331, 26);
        set(0xd3d2, 0x01);
    }
    int spoke = 0;

    virtual void frame(const std::vector<std::string>& keys, const std::vector<std::string>& fresh) override{
        if (m_wait > 0){
            m_wait--;
            if (m_wait == 0){
                set(0xd335, 0);
            }
            return;
        }
        static const char* const KEYS[4] = {"UP", "RIGHT", "DOWN", "LEFT"};
        const int x = get(0xd330);
        const int y = get(0xd331);
        if (get(0xd32f) == 0){
            //  The Fighting Club, the Lightning Club and the Rock Club are on the way.
            static const int NEXT[13][4] = {
                {}, {6, 3, 0, 0}, {0, 11, 4, 0}, {6, 5, 0, 1}, {2, 12, 6, 0}, {7, 0, 0, 3}, {4, 12, 3, 1}, {9, 0, 5, 8}, {10, 9, 7, 12},
                {10, 0, 7, 8}, {0, 9, 9, 8}, {0, 8, 12, 2}, {11, 8, 3, 4}
            };
            const int spot = get(0xd32e);
            for (int direction = 0; direction < 4; direction++){
                if (has(fresh, KEYS[direction]) && NEXT[spot][direction] != 0){
                    set(0xd32e, NEXT[spot][direction]);
                    m_wait = 10;
                    return;
                }
            }
            if (has(fresh, "A")){
                set(0xd32f, spot == 4 ? 7 : 1);
                set(0xd330, 14);
                set(0xd331, 26);
                m_wait = 40;
            }
            return;
        }
        for (int direction = 0; direction < 4; direction++){
            if (!has(keys, KEYS[direction])){
                continue;
            }
            set(0xd334, direction);
            const int to_x = x + (direction == 1 ? 2 : direction == 3 ? -2 : 0);
            const int to_y = y + (direction == 2 ? 2 : direction == 0 ? -2 : 0);
            const bool shut = (get(0xd133 + (to_y / 2) * 16 + to_x / 2) & 0xc0) != 0 || person_at(to_x, to_y);
            if (!shut){
                set(0xd330, to_x);
                set(0xd331, to_y);
                set(0xd335, 1);
                m_wait = 15;
                if (to_y == 30 && (to_x == 14 || to_x == 16)){
                    set(0xd32f, 0);
                }
            }
            return;
        }
        if (has(fresh, "A")){
            const int direction = get(0xd334);
            spoke += person_at(x + (direction == 1 ? 2 : direction == 3 ? -2 : 0), y + (direction == 2 ? 2 : direction == 0 ? -2 : 0)) ? 1 : 0;
        }
    }

private:
    int m_wait = 0;
    bool person_at(int x, int y){
        return (x == get(0xd34c) && y == get(0xd34d)) || (x == get(0xd358) && y == get(0xd359));
    }
};


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Header"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallDuel game;
        checks.check(make_trading_card_game_expert(game.memory, card_header()) != nullptr, "the American cartridge");
        CartridgeHeader header = card_header();
        header.code = "AXQP";
        checks.check(make_trading_card_game_expert(game.memory, header) == nullptr, "another edition");
        header = card_header();
        header.title = "POKEMON RED";
        checks.check(make_trading_card_game_expert(game.memory, header) == nullptr, "another game");
        MadeUpBus empty;
        checks.check(make_trading_card_game_expert(empty, card_header()) == nullptr, "a cartridge with its tables elsewhere");
        return checks.result();
    }
};

class Test_Rules : public UnitTest{
public:
    Test_Rules() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Rules"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        //  Fire, Grass, Lightning, Water, Fighting, Psychic, Colorless.
        checks.check(missing_energy({2, 0, 0, 0, 0, 0, 1}, {2, 0, 0, 0, 0, 0, 2}).empty(), "paid");
        checks.check(missing_energy({2, 0, 0, 0, 0, 0, 1}, {3, 0, 0, 0, 0, 0, 0}).empty(), "another color pays for any kind");
        checks.check(missing_energy({2, 0, 0, 0, 0, 0, 1}, {1, 0, 0, 1, 0, 0, 0}) == "1 Fire", "one color lacks");
        checks.check(missing_energy({1, 0, 0, 0, 0, 0, 2}, {1, 0, 0, 0, 0, 0, 0}) == "2 of any kind", "any kind lacks");
        checks.check(missing_energy({1, 0, 0, 0, 0, 0, 1}, {0, 0, 0, 0, 0, 0, 2}) == "1 Fire", "colorless does not pay for a color");

        const auto damage = [](int base, int color, int weakness, int resistance, int plus, int shields, bool doubled){
            Hit hit;
            hit.damage = base;
            hit.color = color;
            hit.weakness = weakness;
            hit.resistance = resistance;
            hit.plus_powers = plus;
            hit.defenders = shields;
            hit.doubled = doubled;
            return hit_damage(hit);
        };
        checks.check(damage(30, 0, 0, 0, 0, 0, false) == 30, "plain");
        checks.check(damage(30, 0, 0x80, 0, 0, 0, false) == 60, "weak");
        checks.check(damage(30, 5, 0x04, 0, 0, 0, false) == 60, "weak to Psychic");
        checks.check(damage(30, 6, 0xff, 0xff, 0, 0, false) == 30, "Colorless knows no weakness");
        checks.check(damage(20, 4, 0, 0x08, 0, 0, false) == 0, "resisted to nothing");
        checks.check(damage(20, 4, 0, 0x08, 1, 0, false) == 10, "PlusPower comes after the resistance");
        checks.check(damage(40, 0, 0x80, 0, 1, 1, false) == 70, "PlusPower and Defender");
        checks.check(damage(40, 0, 0x80, 0, 0, 0, true) == 160, "doubled");
        checks.check(damage(0, 0, 0x80, 0, 2, 0, false) == 0, "an attack without damage stays so");
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Sees"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallDuel game;
        const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
        const std::string first = expert->sees();
        for (const char* const part : {
            "Duel against Pip, turn 3, yours", "Prizes still to take: you 6, other side 6", "Energy not played yet",
            "Active: Flamelet (Fire, 50 HP, Basic; Spark: 1 Fire, 10; weak to Water, resists nothing, retreat 1), 50/50 HP, energy 1 Fire",
            "Attack Spark (1 Fire, 10): now 20 to Leafkin (40 HP left, weak to it)", "Bench 1: Flamelet, 50/50 HP, energy nothing",
            "It has Vine (1 Grass, 20): now 20 to Flamelet", "Many Leaves (1 Grass + 2 Colorless, 10 times a number): still needs 2 of any kind",
            "2x Fire Energy", "Flameron (Fire, 90 HP, Stage 1 from Flamelet; Pokemon Power Warm Coat (Once a turn, heal 10.); Blaze",
            "Old Map (Trainer: Look at 5 cards, take 1.)", "evolve: Flameron on the active one", "put on the bench: Stoney",
            "The other side can do 20 to your active Pokemon"
        }){
            checks.check(holds(first, part), std::string("not seen: ") + part);
        }
        checks.check(checks.failures.empty(), first);
        checks.check(!holds(expert->sees(), "Once a turn, heal 10."), "a card is explained once");
        checks.check(holds(expert->run(call_of("duel_info"), game).text, "Once a turn, heal 10."), "duel_info explains again");

        //  An energy for the next attack, not one that does not help.
        game.put(0xc200, 0, 2, 90);
        checks.check(holds(expert->advice(), "one energy: Double Colorless Energy on the active Flameron for Blaze (then 1 more)") ||
            holds(expert->advice(), "one energy: Fire Energy on the active Flameron for Blaze (then 1 more)"), expert->advice());
        game.set(0xc200 + 4, 0x10);
        checks.check(holds(expert->advice(), "Flameron for Blaze"), expert->advice());
        game.set(0xc200 + 7, 0x10);
        checks.check(holds(expert->advice(), "Blaze (2 Fire + 1 Colorless, 50): now 100 to Leafkin (40 HP left, weak to it), knocks it out"),
            expert->advice());
        game.set(0xc2f0, 0x82);
        checks.check(holds(expert->sees(), "asleep and poisoned") && !holds(expert->advice(), "attack Blaze"), "asleep: " + expert->sees());
        game.set(0xcc05, 0xc3);
        checks.check(holds(expert->advice(), "other side's turn"), "the turn of the other side");

        SmallWorld world;
        const std::unique_ptr<GameExpert> outside = make_trading_card_game_expert(world.memory, card_header());
        const std::string room = outside->sees();
        checks.check(holds(room, "Mason Laboratory, you are at (14,26)") && holds(room, "Dr. Test (8,8), Pip (20,12)") &&
            holds(room, "Exits: world map (14,30)") && holds(room, "Medals: 1 of 8. Next: beat Gene, master of the Rock Club"), room);
        world.set(0xd3d2, 0xff);
        checks.check(holds(outside->advice(), "the four Grand Masters"), outside->advice());
        world.set(0xd3d8, 0x02);
        checks.check(holds(outside->advice(), "the story is over"), outside->advice());
        checks.check(outside->run(call_of("attack", "{\"name\":\"Spark\"}"), world).is_error, "no attack without a duel");
        return checks.result();
    }
};

class Test_Cards : public UnitTest{
public:
    Test_Cards() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Cards"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        //  From each menu that may be open the main menu is found first.
        for (const SmallDuel::Open start : {
            SmallDuel::Open::MAIN, SmallDuel::Open::HAND, SmallDuel::Open::CARD, SmallDuel::Open::FIELD, SmallDuel::Open::ATTACKS,
            SmallDuel::Open::PICTURE
        }){
            for (int item = 0; item < 6; item++){
                SmallDuel game;
                game.slow = item % 2 == 0 ? 1 : 4;
                const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
                game.set(0xcbc6, item);
                game.show(start);
                const PlayResult result = expert->run(call_of("play_card", "{\"card\":\"fire energy\",\"on\":1}"), game);
                checks.check(!result.is_error && game.cards_at(0xc200, 0x11).size() == 2 && game.get(0xcc0b) == 1 && game.open == SmallDuel::Open::MAIN &&
                    game.frames < 1200, "energy from menu " + std::to_string((int)start) + "/" + std::to_string(item) + ": " + result.text);
            }
        }
        SmallDuel game;
        const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
        const auto run = [&](const std::string& name, const std::string& input){ return expert->run(call_of(name, input), game); };

        PlayResult result = run("play_card", "{\"card\":\"Flameron\",\"on\":0}");
        checks.check(!result.is_error && game.get(0xc2bb) == 2 && holds(result.text, "Flameron is played"), result.text);
        result = run("play_card", "{\"card\":\"Stoney\"}");
        checks.check(!result.is_error && game.get(0xc2ef) == 3, "a basic one: " + result.text);
        result = run("play_card", "{\"card\":\"double\",\"on\":0}");
        checks.check(!result.is_error && game.cards_at(0xc200, 0x10).size() == 4, "part of a name: " + result.text);
        result = run("play_card", "{\"card\":\"Fire Energy\",\"on\":0}");
        checks.check(result.is_error && holds(result.text, "once a turn"), "a second energy: " + result.text);
        result = run("play_card", "{\"card\":\"Old Map\"}");
        checks.check(!result.is_error && holds(result.text, "Old Map is played") && (game.get(0xc203) == 2), "a trainer: " + result.text);
        result = run("play_card", "{\"card\":\"Leafkin\"}");
        checks.check(result.is_error && holds(result.text, "no such card in the hand: Fire Energy"), result.text);
        result = run("attack", "{\"name\":\"Blaze\"}");
        checks.check(result.is_error && holds(result.text, "still needs 1 Fire"), result.text);
        result = run("play_card", "{\"card\":\"Fire Energy\",\"on\":5}");
        checks.check(result.is_error, "a place without a Pokemon");

        //  Retreat: one energy goes, the bench comes.
        SmallDuel other;
        const std::unique_ptr<GameExpert> second = make_trading_card_game_expert(other.memory, card_header());
        result = second->run(call_of("retreat", "{\"to\":1}"), other);
        checks.check(!result.is_error && other.get(0xc2bb) == 1 && other.get(0xc206) == 2 && holds(result.text, "is back on the bench"), result.text);
        result = second->run(call_of("retreat", "{\"to\":1}"), other);
        checks.check(result.is_error && holds(result.text, "needs 1 energy to retreat and has 0"), result.text);
        return checks.result();
    }
};

class Test_Turns : public UnitTest{
public:
    Test_Turns() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Turns"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const int slow : {1, 4}){
            SmallDuel game;
            game.slow = slow;
            const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
            PlayResult result = expert->run(call_of("attack", "{\"name\":\"Spark\"}"), game);
            checks.check(!result.is_error && game.get(0xc3c8) == 20 && game.get(0xc2c8) == 40 && holds(result.text, "It is your turn"), result.text);
            checks.check(game.get(0xcc05) == 0xc2 && game.open == SmallDuel::Open::MAIN, "back in the menu");
            //  The second knocks it out: a prize, and the turn after that.
            result = expert->run(call_of("attack", "{\"name\":\"spark\"}"), game);
            checks.check(!result.is_error && game.prizes_taken == 1 && game.get(0xc2ec) == 0x1f && holds(result.text, "you 5, other side 6"), result.text);
            result = expert->run(call_of("end_turn"), game);
            checks.check(!result.is_error && game.get(0xc2c8) == 20 && holds(result.text, "The turn is ended. It is your turn"), result.text);
        }
        {
            //  Knocked out: the next one is chosen, then it goes on.
            SmallDuel game;
            game.rival_damage = 60;
            const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
            game.put(0xc200, 2, 8, 60);
            PlayResult result = expert->run(call_of("end_turn"), game);
            checks.check(!result.is_error && holds(result.text, "was knocked out") && holds(result.text, "2: Stoney (60 HP"), result.text);
            result = expert->run(call_of("pick", "{\"item\":2}"), game);
            checks.check(!result.is_error && game.get(0xc2bb) == 8 && holds(result.text, "It is your turn"), result.text);
        }
        {
            //  A question in the middle of an attack.
            for (const int answer : {1, 2}){
                SmallDuel game;
                game.asks_after_attack = true;
                const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
                PlayResult result = expert->run(call_of("attack", "{\"name\":\"Spark\"}"), game);
                checks.check(!result.is_error && holds(result.text, "yes or no") && game.answered < 0, result.text);
                result = expert->run(call_of("pick", "{\"item\":" + std::to_string(answer) + "}"), game);
                checks.check(game.answered == answer - 1 && holds(result.text, "It is your turn"), "answer " + std::to_string(answer) + ": " + result.text);
            }
        }
        {
            SmallDuel game;
            const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
            game.show(SmallDuel::Open::HAND);
            const PlayResult result = expert->run(call_of("pick", "{\"card\":\"stoney\"}"), game);
            checks.check(!result.is_error && game.open == SmallDuel::Open::CARD && holds(result.text, "A menu with 2 items"), result.text);
            game.set(0xc2f0, 3);
            checks.check(expert->run(call_of("attack", "{\"name\":\"Spark\"}"), game).is_error, "paralyzed");
        }
        return checks.result();
    }
};

class Test_Walks : public UnitTest{
public:
    Test_Walks() : UnitTest("AIPlaysAll::AiPlays::TradingCardGame::Walks"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallWorld game;
        const std::unique_ptr<GameExpert> expert = make_trading_card_game_expert(game.memory, card_header());
        const auto run = [&](const std::string& name, const std::string& input){ return expert->run(call_of(name, input), game); };
        PlayResult result = run("walk_to", "{\"to\":\"dr\"}");
        checks.check(!result.is_error && game.spoke == 1 && holds(result.text, "Beside Dr. Test and spoke"), "to a person: " + result.text);
        result = run("walk_to", "{\"x\":4,\"y\":4}");
        checks.check(!result.is_error && game.get(0xd330) == 4 && game.get(0xd331) == 4, "to a place: " + result.text);
        checks.check(run("walk_to", "{\"to\":\"nobody\"}").is_error, "to nobody");
        checks.check(run("travel", "{\"to\":\"Rock Club\"}").is_error, "travel in a room");
        checks.check(run("walk_to", "{\"x\":0,\"y\":0}").is_error, "into a wall");
        result = run("walk_to", "{\"to\":\"world map\"}");
        checks.check(!result.is_error && game.get(0xd32f) == 0 && holds(result.text, "Went out. World map"), "out: " + result.text);
        result = run("travel", "{\"to\":\"rock\"}");
        checks.check(!result.is_error && game.get(0xd32e) == 4 && game.get(0xd32f) == 7 && holds(result.text, "Inside. Rock Club (entrance)"), result.text);
        return checks.result();
    }
};

}


void add_tests_TradingCardGame(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Rules>();
    database.add<Test_Sees>();
    database.add<Test_Cards>();
    database.add<Test_Turns>();
    database.add<Test_Walks>();
}


}
}
}

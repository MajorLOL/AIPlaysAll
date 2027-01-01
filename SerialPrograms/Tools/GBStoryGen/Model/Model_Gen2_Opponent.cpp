/*  Game Boy Story Generator: Gold, Silver, Crystal: rare moves, and what the
 *  opponent chooses
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/battle/move_effects/ and engine/battle/ai/. The opponent does
 *  not change its Pokemon of its own accord, as the game's sometimes do.
 *
 */

#include <algorithm>
#include "Model_Gen2_Battle.h"
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


//
//  Commands of single moves
//

Task<void> Game::heal_self(Fight& fight, int part){
    Fighter& user = fight.user();
    if (hp(user) >= full_hp(user)){
        co_await Frames{40};
        co_await battle_text("HPIsFullText");
        co_return;
    }
    co_await Frames{60};
    co_await hurt(fight, user.enemy, -std::max(1, full_hp(user) * part / 4));
    co_await battle_text("RegainedHealthText");
}
Task<bool> Game::rare_command(Fight& fight, const std::vector<std::string>& commands, const std::string& command, int depth){
    Fighter& user = fight.user();
    Fighter& target = fight.target();
    const bool own = fight.turn == 0;
    bool failed = false;
    if (command == "heal"){
        if (user.move == number("REST") && hp(user) < full_hp(user)){
            const bool ill = get(user.mon + InBattle::STATUS) != 0;
            set(user.mon + InBattle::STATUS, 3);
            put(user, States::TOXIC, false);
            work_out_stats(user);
            co_await battle_text(ill ? "RestedText" : "WentToSleepText");
            co_await hurt(fight, user.enemy, -full_hp(user));
            co_await battle_text("RegainedHealthText");
        }else{
            co_await heal_self(fight, 2);
        }
    }else if (command == "healmorn" || command == "healday" || command == "healnite"){
        const int best = command == "healmorn" ? 0 : command == "healday" ? 1 : 2;
        int part = time_of_day() == best ? 2 : 1;
        if (fight.weather != 0){
            part = fight.weather == number("WEATHER_SUN") ? 2 * part : 1;
        }
        co_await heal_self(fight, part);
    }else if (command == "screen"){
        const bool light = user.effect == number("EFFECT_LIGHT_SCREEN");
        const int bit = light ? LIGHT_SCREEN : REFLECT;
        failed = (get(user.screens) & bit) != 0;
        if (!failed){
            set(user.screens, get(user.screens) | bit);
            (light ? user.light_screen : user.reflect) = 5;
            co_await Frames{60};
            co_await battle_text(light ? "LightScreenEffectText" : "ReflectEffectText");
        }
    }else if (command == "safeguard"){
        failed = (get(user.screens) & SAFEGUARD) != 0;
        if (!failed){
            set(user.screens, get(user.screens) | SAFEGUARD);
            user.safeguard = 5;
            co_await Frames{60};
            co_await battle_text("CoveredByVeilText");
        }
    }else if (command == "spikes"){
        failed = (get(target.screens) & SPIKES) != 0;
        if (!failed){
            set(target.screens, get(target.screens) | SPIKES);
            co_await Frames{60};
            co_await battle_text("SpikesText");
        }
    }else if (command == "clearhazards"){
        if (has(user, States::LEECH_SEED)){
            put(user, States::LEECH_SEED, false);
            co_await battle_text("ShedLeechSeedText");
        }
        if ((get(user.screens) & SPIKES) != 0){
            set(user.screens, get(user.screens) & ~SPIKES);
            co_await battle_text("BlewSpikesText");
        }
        if (user.wrap > 0){
            user.wrap = 0;
            set_word(m_at.wStringBuffer1, move(user.wrap_move).name, 13);
            co_await battle_text("ReleasedByText");
        }
    }else if (command == "resetstats"){
        for (Fighter& one : fight.side){
            for (int c = 0; c < 8; c++){
                set(one.levels + c, 7);
            }
            work_out_stats(one);
        }
        co_await Frames{60};
        co_await battle_text("EliminatedStatsText");
    }else if (command == "mist"){
        failed = has(user, States::MIST);
        put(user, States::MIST, true);
        if (!failed){
            co_await battle_text("MistText");
        }
    }else if (command == "focusenergy"){
        failed = has(user, States::FOCUS_ENERGY);
        put(user, States::FOCUS_ENERGY, true);
        if (!failed){
            co_await battle_text("GettingPumpedText");
        }
    }else if (command == "substitute"){
        const int cost = full_hp(user) / 4;
        co_await Frames{40};
        if (has(user, States::SUBSTITUTE)){
            co_await battle_text("HasSubstituteText");
        }else if (hp(user) <= cost){
            co_await battle_text("TooWeakSubText");
        }else{
            put(user, States::SUBSTITUTE, true);
            user.substitute = cost;
            user.wrap = 0;
            co_await hurt(fight, user.enemy, cost);
            co_await battle_text("MadeSubstituteText");
        }
    }else if (command == "leechseed"){
        const bool immune = is_type(target, number("GRASS"));
        failed = fight.missed || has(target, States::SUBSTITUTE) || has(target, States::LEECH_SEED);
        if (immune){
            co_await did_not_work(fight, "DoesntAffectText");
        }else if (failed){
            co_await did_not_work(fight, "EvadedText");
        }else{
            put(target, States::LEECH_SEED, true);
            co_await Frames{60};
            co_await battle_text("WasSeededText");
        }
        failed = false;
    }else if (command == "splash"){
        co_await Frames{60};
        co_await battle_text("NothingHappenedText");
    }else if (command == "protect" || command == "endure"){
        int odds = 0xff;
        for (int c = 0; c < user.protects; c++){
            odds /= 2;
        }
        failed = opponent_went_first(fight) || has(user, States::SUBSTITUTE) || random(255) >= odds;
        user.protects = failed ? 0 : user.protects + 1;
        if (!failed){
            put(user, command == "protect" ? States::PROTECT : States::ENDURE, true);
            co_await battle_text(command == "protect" ? "ProtectedItselfText" : "BracedItselfText");
        }
    }else if (command == "destinybond"){
        put(user, States::DESTINY_BOND, true);
        co_await battle_text("DestinyBondEffectText");
    }else if (command == "arenatrap"){
        failed = hidden(target) || has(user, States::CANT_RUN);
        put(user, States::CANT_RUN, true);
        if (!failed){
            co_await battle_text("CantEscapeNowText");
        }
    }else if (command == "nightmare"){
        failed = hidden(target) || has(target, States::SUBSTITUTE) || (get(target.mon + InBattle::STATUS) & ASLEEP) == 0 || has(target, States::NIGHTMARE);
        if (!failed){
            put(target, States::NIGHTMARE, true);
            co_await battle_text("StartedNightmareText");
        }
    }else if (command == "curse"){
        if (is_type(user, number("GHOST"))){
            failed = hidden(target) || has(target, States::SUBSTITUTE) || has(target, States::CURSE);
            if (!failed){
                put(target, States::CURSE, true);
                co_await hurt(fight, user.enemy, std::max(1, full_hp(user) / 2));
                co_await battle_text("PutACurseText");
            }
        }else if (get(user.levels + ATTACK) >= 13 && get(user.levels + DEFENSE) >= 13){
            set_word(m_at.wStringBuffer2, stat_name(ABILITY), 13);
            co_await battle_text("WontRiseAnymoreText");
        }else{
            co_await Frames{60};
            if (get(user.levels + SPEED) > 1){
                set(user.levels + SPEED, get(user.levels + SPEED) - 1);
                work_out_stats(user);
                fight.stat = SPEED;
                fight.stat_by_two = false;
                fight.message = 0;
                co_await print(filled("<USER>'s\n") + stat_name(SPEED) + " fell!\r");
            }
            for (const int which : {ATTACK, DEFENSE}){
                fight.missed = false;
                raise_stat(fight, which, false);
                co_await stat_up_message(fight);
            }
        }
    }else if (command == "foresight"){
        failed = fight.missed || hidden(target) || has(target, States::IDENTIFIED);
        if (!failed){
            put(target, States::IDENTIFIED, true);
            co_await battle_text("IdentifiedText");
        }
    }else if (command == "perishsong"){
        failed = has(user, States::PERISH) && has(target, States::PERISH);
        for (Fighter& one : fight.side){
            if (!has(one, States::PERISH)){
                put(one, States::PERISH, true);
                one.perish = 4;
            }
        }
        if (!failed){
            co_await battle_text("StartPerishText");
        }
    }else if (command == "startrain" || command == "startsun" || command == "startsandstorm"){
        const int weather = number(command == "startrain" ? "WEATHER_RAIN" : command == "startsun" ? "WEATHER_SUN" : "WEATHER_SANDSTORM");
        failed = command == "startsandstorm" && fight.weather == weather;
        if (!failed){
            fight.weather = weather;
            fight.weather_turns = 5;
            set(m_at.wBattleWeather, weather);
            co_await Frames{60};
            co_await battle_text(command == "startrain" ? "DownpourText" : command == "startsun" ? "SunGotBrightText" : "SandstormBrewedText");
        }
    }else if (command == "attract"){
        const int gender = gender_of(user.own_species, user.dvs);
        failed = fight.missed || gender == 2 || gender_of(target.own_species, target.dvs) != 1 - gender || hidden(target) || has(target, States::IN_LOVE);
        if (!failed){
            put(target, States::IN_LOVE, true);
            co_await battle_text("FellInLoveText");
        }
    }else if (command == "bellydrum"){
        failed = hp(user) <= full_hp(user) / 2 || get(user.levels + ATTACK) >= 13;
        if (!failed){
            co_await hurt(fight, user.enemy, std::max(1, full_hp(user) / 2));
            set(user.levels + ATTACK, 13);
            work_out_stats(user);
            co_await battle_text("BellyDrumText");
        }
    }else if (command == "psychup"){
        failed = true;
        for (int c = 0; c < 7; c++){
            failed = failed && get(target.levels + c) == 7;
        }
        if (!failed){
            for (int c = 0; c < 7; c++){
                set(user.levels + c, get(target.levels + c));
            }
            work_out_stats(user);
            co_await battle_text("CopiedStatsText");
        }
    }else if (command == "healbell"){
        put(user, States::NIGHTMARE, false);
        set(user.mon + InBattle::STATUS, 0);
        const int first = own ? m_at.wPartyMons : m_at.wOTPartyMons;
        for (int c = 0; c < (own ? team_size() : fight.trainer ? get(m_at.wOTPartyCount) : 1); c++){
            set(first + c * Mon::LENGTH + Mon::STATUS, 0);
        }
        work_out_stats(user);
        co_await battle_text("BellChimedText");
    }else if (command == "defrostopponent"){
        raise_stat(fight, ATTACK, false);
        co_await stat_up_message(fight);
    }else if (command == "payday"){
        if (own){
            fight.coins += 5 * get(user.mon + InBattle::LEVEL);
        }
        co_await battle_text("CoinsScatteredText");
    }else if (command == "thief"){
        const int from = target.mon + InBattle::ITEM;
        const int to = user.mon + InBattle::ITEM;
        if (get(to) != 0 || get(from) == 0 || fight.effect_failed){
            co_return true;
        }
        set(to, get(from));
        set(from, 0);
        const int places[2] = {party_place(user), party_place(target)};
        if (places[0] != 0){
            set(places[0] + Mon::ITEM, get(to));
        }
        if (places[1] != 0){
            set(places[1] + Mon::ITEM, 0);
        }
        set_word(m_at.wStringBuffer1, item_name(get(to)), 13);
        co_await battle_text("StoleText");
    }else if (command == "getmagnitude"){
        const std::vector<int64_t>& rows = table("MagnitudePower");
        const int roll = random(256);
        size_t c = 0;
        while (c + 5 < rows.size() && rows[c] < roll){
            c += 3;
        }
        fight.calc_power = (int)rows[c + 1];
        set(text().address("wTextDecimalByte"), rows[c + 2]);
        co_await battle_text("MagnitudeText");
    }else if (command == "present"){
        const int roll = random(256);
        if (roll >= 204){
            end_move(fight);
            if (hp(target) >= full_hp(target)){
                co_await battle_text("PresentFailedText");
            }else{
                co_await hurt(fight, target.enemy, -part_of_hp(target, 4));
                hand_turn(fight, 1 - fight.turn);
                co_await battle_text("RegainedHealthText");
                hand_turn(fight, 1 - fight.turn);
            }
            co_return true;
        }
        fight.calc_power = roll < 102 ? 40 : roll < 178 ? 80 : 120;
    }else if (command == "lockon"){
        if (has(target, States::SUBSTITUTE) || fight.missed){
            co_await did_not_work(fight, "DidntAffect1Text");
        }else{
            put(target, States::LOCK_ON, true);
            co_await battle_text("TookAimText");
        }
    }else if (command == "disable" || command == "encore" || command == "spite"){
        const int last = command == "encore" ? target.last_move : target.last_counter;
        int slot = -1;
        for (int c = 0; c < 4; c++){
            if (last != 0 && get(target.mon + InBattle::MOVES + c) == last){
                slot = c;
                break;
            }
        }
        const bool encores = command == "encore";
        failed = fight.missed || slot < 0 || (get(target.mon + InBattle::PP + slot) & 63) == 0 || (command == "disable" && get(target.disable) != 0);
        failed = failed || (encores && (has(target, States::ENCORED) || last == number("ENCORE") || last == number("MIRROR_MOVE")));
        if (failed){
            co_await did_not_work(fight, command == "disable" ? "ButItFailedText" : "DidntAffect1Text");
        }else if (command == "disable"){
            set(target.disable, (slot + 1) << 4 | (2 + random(7)));
            target.disabled_move = last;
            set_word(m_at.wStringBuffer1, move(last).name, 13);
            co_await battle_text("WasDisabledText");
        }else if (encores){
            put(target, States::ENCORED, true);
            target.encore = 3 + random(4);
            if (!opponent_went_first(fight)){
                target.slot = slot;
                load_move(target, last);
            }
            co_await battle_text("GotAnEncoreText");
        }else{
            const int place = target.mon + InBattle::PP + slot;
            const int gone = std::min(get(place) & 63, 2 + random(4));
            set(place, get(place) - gone);
            const int member = party_place(target);
            if (member != 0 && !has(target, States::TRANSFORMED)){
                set(member + Mon::PP + slot, get(place));
            }
            set(text().address("wTextDecimalByte"), gone);
            set_word(m_at.wStringBuffer1, move(last).name, 13);
            co_await battle_text("SpiteEffectText");
        }
        failed = false;
    }else if (command == "painsplit"){
        failed = fight.missed || has(target, States::SUBSTITUTE);
        if (!failed){
            const int half = (hp(user) + hp(target)) / 2;
            co_await hurt(fight, user.enemy, hp(user) - half);
            co_await hurt(fight, target.enemy, hp(target) - half);
            co_await battle_text("SharedPainText");
        }
    }else if (command == "conversion" || command == "conversion2"){
        //  (Which type it takes is left to chance; no story needs it.)
        const int slot = random(4);
        const int known = get(user.mon + InBattle::MOVES + slot);
        failed = fight.missed || known == 0;
        if (!failed){
            set(user.mon + InBattle::TYPES, move(known).type);
            set(user.mon + InBattle::TYPES + 1, move(known).type);
            co_await Frames{60};
            co_await battle_text("TransformedTypeText");
        }
    }else if (command == "transform"){
        failed = has(target, States::TRANSFORMED) || hidden(target);
        if (!failed){
            put(user, States::TRANSFORMED, true);
            set(user.mon, get(target.mon));
            for (int c = 0; c < 4; c++){
                const int known = get(target.mon + InBattle::MOVES + c);
                set(user.mon + InBattle::MOVES + c, known);
                set(user.mon + InBattle::PP + c, known == 0 ? 0 : known == number("SKETCH") ? 1 : 5);
            }
            for (int c = 0; c < 2; c++){
                set(user.mon + InBattle::DVS + c, get(target.mon + InBattle::DVS + c));
                set(user.mon + InBattle::TYPES + c, get(target.mon + InBattle::TYPES + c));
            }
            for (int c = 0; c < 7; c++){
                set(user.levels + c, get(target.levels + c));
            }
            std::copy(std::begin(target.plain), std::end(target.plain), std::begin(user.plain));
            work_out_stats(user);
            set_word(m_at.wStringBuffer1, species(get(target.mon)).name, 11);
            co_await Frames{100};
            co_await battle_text("TransformedText");
        }
    }else if (command == "mimic"){
        const int last = target.last_counter;
        failed = fight.missed || last == 0 || last == number("STRUGGLE") || hidden(target);
        for (int c = 0; c < 4; c++){
            failed = failed || get(user.mon + InBattle::MOVES + c) == last;
        }
        if (!failed){
            set(user.mon + InBattle::MOVES + user.slot, last);
            set(user.mon + InBattle::PP + user.slot, 5);
            set_word(m_at.wStringBuffer1, move(last).name, 13);
            co_await battle_text("MimicLearnedMoveText");
        }
    }else if (command == "sketch"){
        const int last = target.last_counter;
        failed = last == 0 || last == number("STRUGGLE") || has(target, States::SUBSTITUTE) || has(user, States::TRANSFORMED);
        if (!failed){
            for (const int place : {user.mon + InBattle::MOVES, party_place(user) + Mon::MOVES}){
                if (place > Mon::MOVES){
                    set(place + user.slot, last);
                }
            }
            set(user.mon + InBattle::PP + user.slot, move(last).pp);
            if (party_place(user) != 0){
                set(party_place(user) + Mon::PP + user.slot, move(last).pp);
            }
            set_word(m_at.wStringBuffer1, move(last).name, 13);
            co_await battle_text("SketchedText");
        }
    }else if (command == "metronome" || command == "mirrormove" || command == "sleeptalk"){
        int next = 0;
        if (command == "metronome"){
            do{
                next = 1 + random((int)m_data->moves.size() - 1);
            }while (is_in("MetronomeExcepts", next) || has_move(user, next));
        }else if (command == "mirrormove"){
            next = target.last_counter;
            next = has_move(user, next) ? 0 : next;
        }else if ((get(user.mon + InBattle::STATUS) & ASLEEP) != 0){
            std::vector<int> fit;
            for (int c = 0; c < 4; c++){
                const int known = get(user.mon + InBattle::MOVES + c);
                const auto takes_two = [&]{
                    for (const char* const effect : {"EFFECT_SKULL_BASH", "EFFECT_RAZOR_WIND", "EFFECT_SKY_ATTACK", "EFFECT_SOLARBEAM", "EFFECT_FLY", "EFFECT_BIDE"}){
                        if (move(known).effect == number(effect)){
                            return true;
                        }
                    }
                    return false;
                };
                if (known != 0 && known != user.move && known != user.disabled_move && !takes_two()){
                    fit.push_back(known);
                }
            }
            next = fit.empty() ? 0 : fit[(size_t)random((int)fit.size())];
        }
        if (next == 0 || depth > 2){
            co_await battle_text(command == "mirrormove" ? "MirrorMoveFailedText" : "ButItFailedText");
            end_move(fight);
            co_return true;
        }
        co_await Frames{40};
        load_move(user, next);
        user.charging = true;
        co_await do_move(fight, depth + 1);
        user.charging = false;
        end_move(fight);
    }else if (command == "snore"){
        if ((get(user.mon + InBattle::STATUS) & ASLEEP) == 0){
            fight.damage = 0;
            co_await battle_text("ButItFailedText");
            end_move(fight);
        }
    }else if (command == "fakeout"){
        if (!fight.missed){
            if (has(target, States::SUBSTITUTE) || (get(target.mon + InBattle::STATUS) & (FROZEN | ASLEEP)) != 0 || opponent_went_first(fight)){
                fight.missed = true;
            }else{
                put(target, States::FLINCHED, true);
            }
        }
    }else if (command == "counter" || command == "mirrorcoat"){
        const int last = target.last_counter;
        const bool special = last != 0 && move(last).type >= number("SPECIAL");
        fight.missed = true;
        if (last == 0 || move(last).effect == user.effect || !opponent_went_first(fight) || move(last).power == 0 || special != (command == "mirrorcoat") || fight.damage == 0 || effectiveness_on(target, user.type) == 0){
            co_return true;
        }
        fight.damage = std::min(0xffff, 2 * fight.damage);
        fight.missed = false;
    }else if (command == "storeenergy"){
        if (!has(user, States::BIDE)){
            co_return true;
        }
        if (--user.rolls > 0){
            co_await battle_text("StoringEnergyText");
            end_move(fight);
            co_return true;
        }
        put(user, States::BIDE, false);
        co_await battle_text("UnleashedEnergyText");
        load_move(user, number("BIDE"));
        fight.damage = std::min(0xffff, 2 * user.taken);
        fight.missed = fight.damage == 0;
        user.taken = 0;
        skip_to(fight, commands, "unleashenergy");
    }else if (command == "unleashenergy"){
        put(user, States::BIDE, true);
        user.taken = 0;
        user.rolls = 2 + random(2);
        co_await Frames{60};
        end_move(fight);
    }else if (command == "bidefailtext"){
        if (fight.missed){
            co_await did_not_work(fight, fight.modifier == 0 ? "DoesntAffectText" : "ButItFailedText");
        }
    }else if (command == "futuresight"){
        failed = user.future > 0;
        if (!failed){
            user.future = 4;
            user.future_damage = std::max(1, fight.damage * (217 + random(39)) / 255);
            co_await battle_text("ForesawAttackText");
        }
        fight.damage = 0;
        end_move(fight);
    }else if (command == "beatup"){
        fight.damage = 0;
        const int members = own ? team_size() : fight.trainer ? get(m_at.wOTPartyCount) : 1;
        const int member = has(user, States::IN_LOOP) ? std::clamp(members - user.rolls, 0, members - 1) : 0;
        const int place = own ? mon(member) : m_at.wOTPartyMons + member * Mon::LENGTH;
        if (big(place + Mon::HP, 2) == 0 || get(place + Mon::STATUS) != 0){
            skip_to(fight, commands, "buildopponentrage");
            co_return true;
        }
        set_word(m_at.wStringBuffer1, own ? nickname(member) : species(get(place)).name, 11);
        co_await battle_text("BeatUpAttackText");
        fight.attack = species(get(place)).base[1];
        fight.defense = std::max(1, species(get(target.mon)).base[2]);
        fight.level = get(place + Mon::LEVEL);
        fight.calc_power = user.power;
        user.hits = 1;
    }else if (command == "beatupfailtext"){
        failed = user.hits == 0;
        user.hits = 0;
    }else if (command == "teleport" || command == "forceswitch"){
        bool fixed = false;
        for (const char* const one : {"BATTLETYPE_TRAP", "BATTLETYPE_CELEBI", "BATTLETYPE_FORCESHINY", "BATTLETYPE_SUICUNE"}){
            fixed = fixed || (number(one) != 0 && fight.kind == number(one));
        }
        const bool blows = command == "forceswitch";
        const int own_level = get(user.mon + InBattle::LEVEL);
        const int its_level = get(target.mon + InBattle::LEVEL);
        const bool strong = own_level >= its_level || random(own_level + its_level + 1) >= its_level / 4;
        failed = fixed || !strong || (blows ? fight.missed : has(target, States::CANT_RUN) || fight.trainer);
        if (!failed && blows && fight.trainer){
            //  The other side has to bring somebody else, whoever that is.
            std::vector<int> others;
            const int members = own ? get(m_at.wOTPartyCount) : team_size();
            for (int c = 0; c < members; c++){
                const bool stands = own ? big(m_at.wOTPartyMons + c * Mon::LENGTH + Mon::HP, 2) > 0 : able(c);
                if (stands && c != get(own ? m_at.wCurOTMon : m_at.wCurBattleMon)){
                    others.push_back(c);
                }
            }
            failed = others.empty() || !opponent_went_first(fight);
            if (!failed){
                const int next = others[(size_t)random((int)others.size())];
                write_back(target);
                co_await Frames{60};
                if (own){
                    set(m_at.wCurOTMon, next);
                    new_states(fight, target);
                    const int place = m_at.wOTPartyMons + next * Mon::LENGTH;
                    load_battle_mon(fight, true, place, species(get(place)).name);
                    fight.participants = 1 << get(m_at.wCurBattleMon);
                }else{
                    set(m_at.wCurBattleMon, next);
                    fight.participants |= 1 << next;
                    new_states(fight, target);
                    load_battle_mon(fight, false, mon(next), nickname(next));
                }
                target.shown = true;
                draw_battle(fight);
                co_await battle_text("DraggedOutText");
                co_await spikes(fight, own);
                end_move(fight);
                co_return true;
            }
        }else if (!failed){
            fight.forced = true;
            fight.result = 2;
            co_await Frames{60};
            co_await battle_text(!blows ? "FledFromBattleText" : user.move == number("ROAR") ? "FledInFearText" : "BlownAwayText");
        }
    }else if (command == "batonpass"){
        const int from = get(m_at.wCurBattleMon);
        int next = -1;
        if (own && able_members() > 1){
            next = co_await pick_member(fight, true);
        }else if (!own && fight.trainer){
            for (int c = 0; c < get(m_at.wOTPartyCount); c++){
                if (c != get(m_at.wCurOTMon) && big(m_at.wOTPartyMons + c * Mon::LENGTH + Mon::HP, 2) > 0){
                    next = c;
                }
            }
        }
        failed = next < 0 || (own && next == from);
        if (!failed){
            int levels[7];
            for (int c = 0; c < 7; c++){
                levels[c] = get(user.levels + c);
            }
            write_back(user);
            user.shown = false;
            if (own){
                co_await send_out(fight, next);
            }else{
                co_await send_out_enemy(fight, next);
            }
            hand_turn(fight, own ? 0 : 1);
            for (int c = 0; c < 7; c++){
                set(user.levels + c, levels[c]);
            }
            work_out_stats(user);
        }
    }else{
        co_return false;
    }
    if (failed){
        co_await Frames{40};
        co_await did_not_work(fight, "ButItFailedText");
    }
    co_return true;
}
bool Game::has_move(const Fighter& fighter, int wanted) const{
    for (int c = 0; c < 4; c++){
        if (get(fighter.mon + InBattle::MOVES + c) == wanted){
            return true;
        }
    }
    return false;
}


//
//  The opponent
//

//  TryEnemyFlee
bool Game::flees(Fight& fight){
    const Fighter& foe = fight.side[1];
    if (has(fight.side[0], States::CANT_RUN) || foe.wrap > 0 || (get(foe.mon + InBattle::STATUS) & (FROZEN | ASLEEP)) != 0){
        return false;
    }
    if (is_in("AlwaysFleeMons", foe.own_species)){
        return true;
    }
    const int roll = random(256);
    return (roll < 129 && is_in("OftenFleeMons", foe.own_species)) || (roll < 26 && is_in("SometimesFleeMons", foe.own_species));
}
//  What a hit would do on average, for the choice between moves.
int Game::likely_damage(Fight& fight, int one){
    const Fighter kept = fight.side[1];
    const Fight before = fight;
    load_move(fight.side[1], one);
    fight.turn = 1;
    fight.critical = 0;
    int ret = 0;
    if (fight.side[1].power > 0){
        damage_numbers(fight);
        damage_calculation(fight);
        own_type_and_weakness(fight);
        ret = fight.damage;
    }
    fight = before;
    fight.side[1] = kept;
    return ret;
}
void Game::choose_enemy_move(Fight& fight){
    Fighter& foe = fight.side[1];
    const Fighter& own = fight.side[0];
    if (locked_in(foe) || !foe.shown){
        return;
    }
    if (has(foe, States::ENCORED)){
        foe.move = foe.last_move;
        return;
    }
    std::vector<int> usable;
    for (int c = 0; c < 4; c++){
        const int known = get(foe.mon + InBattle::MOVES + c);
        if (known != 0 && (get(foe.mon + InBattle::PP + c) & 63) != 0 && get(foe.disable) >> 4 != c + 1){
            usable.push_back(c);
        }
    }
    if (usable.empty()){
        foe.move = number("STRUGGLE");
        return;
    }
    const auto take = [&](int slot){
        foe.slot = slot;
        foe.move = get(foe.mon + InBattle::MOVES + slot);
    };
    if (!fight.trainer){
        take(usable[(size_t)random((int)usable.size())]);
        return;
    }
    const auto layer = [&](const char* name){ return (fight.cleverness & number(name)) != 0; };
    const int own_status = get(own.mon + InBattle::STATUS);
    std::vector<int> scores;
    int best_damage = 0;
    for (const int slot : usable){
        best_damage = std::max(best_damage, likely_damage(fight, get(foe.mon + InBattle::MOVES + slot)));
    }
    for (const int slot : usable){
        const int known = get(foe.mon + InBattle::MOVES + slot);
        const Move& one = move(known);
        const std::string effect = text().name_of("EFFECT_", one.effect);
        const auto is = [&](const char* wanted){ return effect.find(wanted) != std::string::npos; };
        const int types = effectiveness_on(own, one.type);
        const int damage = likely_damage(fight, known);
        const bool ends_with_up = is("_UP") && one.power == 0;
        const bool ends_with_down = is("_DOWN") && one.power == 0;
        const bool illness = one.power == 0 && (is("SLEEP") || is("POISON") || is("TOXIC") || is("PARALYZE")) && !is("TALK");
        int score = 20;
        if (layer("AI_BASIC")){
            //  What cannot do anything any more.
            const bool useless = (illness && (own_status != 0 || (get(own.screens) & SAFEGUARD) != 0)) ||
                (one.power == 0 && is("CONFUSE") && has(own, States::CONFUSED)) ||
                (is("LEECH_SEED") && (has(own, States::LEECH_SEED) || is_type(own, number("GRASS")))) ||
                (is("DREAM_EATER") && (own_status & ASLEEP) == 0) || (is("NIGHTMARE") && (own_status & ASLEEP) == 0) ||
                (is("LIGHT_SCREEN") && (get(foe.screens) & LIGHT_SCREEN) != 0) || (is("REFLECT") && (get(foe.screens) & REFLECT) != 0) ||
                (is("SPIKES") && (get(own.screens) & SPIKES) != 0) || (is("SUBSTITUTE") && has(foe, States::SUBSTITUTE)) ||
                (is("FOCUS_ENERGY") && has(foe, States::FOCUS_ENERGY)) || (is("MEAN_LOOK") && has(foe, States::CANT_RUN)) ||
                (is("HEAL") && one.power == 0 && hp(foe) >= full_hp(foe)) || (is("SNORE") && (get(foe.mon + InBattle::STATUS) & ASLEEP) == 0);
            score += useless ? 10 : 0;
        }
        if (layer("AI_SETUP") && (ends_with_up || ends_with_down)){
            const bool first_turn = ends_with_up ? foe.turns == 0 : own.turns == 0;
            score += first_turn ? (chance(128) ? -2 : 0) : (chance(30) ? 0 : 2);
        }
        if (layer("AI_TYPES")){
            score += types == 0 ? 10 : one.power == 0 ? 0 : types > 10 ? -1 : types < 10 ? 1 : 0;
        }
        if (layer("AI_OFFENSIVE") && one.power == 0){
            score += 2;
        }
        if (layer("AI_SMART")){
            const int part = hp(foe) * 4 / std::max(1, full_hp(foe));
            if (one.power == 0 && (is("HEAL") || is("MORNING_SUN") || is("SYNTHESIS") || is("MOONLIGHT"))){
                score += part == 0 ? -2 : part >= 2 ? 1 : 0;
            }else if (illness && is("SLEEP")){
                score += chance(128) ? -2 : 0;
            }else if (is("SELFDESTRUCT")){
                score += part >= 2 ? 3 : 0;
            }else if (is("FORCE_SWITCH")){
                score += 1;
            }else if (one.power > 0 && types > 10){
                score -= chance(128) ? 1 : 0;
            }
        }
        if (layer("AI_OPPORTUNIST") && one.power == 0){
            score += hp(foe) * 4 < full_hp(foe) ? 1 : 0;
        }
        if (layer("AI_AGGRESSIVE") && one.power > 1 && damage < best_damage){
            score += 1;
        }
        if (layer("AI_CAUTIOUS") && foe.turns > 0 && one.power == 0 && (is("SPIKES") || is("SCREEN") || is("REFLECT") || is("MIST")) && !chance(230)){
            score += 1;
        }
        if (layer("AI_STATUS") && illness && (types == 0 || (is("POISON") && is_type(own, number("POISON"))))){
            score += 10;
        }
        if (layer("AI_RISKY") && one.power > 0 && damage >= hp(own)){
            score -= 5;
        }
        scores.push_back(score);
    }
    const int lowest = *std::min_element(scores.begin(), scores.end());
    std::vector<int> best;
    for (size_t c = 0; c < usable.size(); c++){
        if (scores[c] == lowest){
            best.push_back(usable[c]);
        }
    }
    take(best[(size_t)random((int)best.size())]);
}
//  The two items of a trainer, for its strongest Pokemon.
Task<bool> Game::enemy_uses_item(Fight& fight){
    Fighter& foe = fight.side[1];
    if (!fight.trainer || (fight.trainer_items[0] == 0 && fight.trainer_items[1] == 0) || locked_in(foe) || hp(foe) == 0){
        co_return false;
    }
    for (int c = 0; c < get(m_at.wOTPartyCount); c++){
        if (get(m_at.wOTPartyMons + c * Mon::LENGTH + Mon::LEVEL) > get(foe.mon + InBattle::LEVEL)){
            co_return false;
        }
    }
    const int status = get(foe.mon + InBattle::STATUS);
    const int now = hp(foe);
    const int full = full_hp(foe);
    const bool always = (fight.item_use & number("ALWAYS_USE")) != 0;
    const bool unknown_use = (fight.item_use & number("UNKNOWN_USE")) != 0;
    for (int& item : fight.trainer_items){
        const auto is = [&](const char* name){ return item == number(name); };
        const bool heals = is("FULL_RESTORE") || is("MAX_POTION") || is("HYPER_POTION") || is("SUPER_POTION") || is("POTION");
        bool use = false;
        if (item == 0){
            continue;
        }
        if (heals){
            use = now * 4 <= full ? (!unknown_use || chance(128)) : now * 2 <= full && (unknown_use ? chance(51) : chance(128));
            use = use || (is("FULL_RESTORE") && !unknown_use && status != 0 && chance(51));
        }else if (is("FULL_HEAL")){
            use = status != 0 && (always || !chance(51));
        }else{
            use = foe.turns == 0 && (always || chance(128));
        }
        if (!use){
            continue;
        }
        const int used = item;
        item = 0;
        hand_turn(fight, 1);
        set_word(m_at.wStringBuffer1, item_name(used), 13);
        tell(m_foe_name + " uses " + item_name(used));
        co_await print(m_foe_name + "\nused " + item_name(used) + "\von " + word(m_at.wEnemyMonNickname, 11) + "!\r");
        const auto was = [&](const char* name){ return used == number(name); };
        if (was("FULL_HEAL") || was("FULL_RESTORE")){
            set(foe.mon + InBattle::STATUS, 0);
            put(foe, States::TOXIC, false);
            put(foe, States::NIGHTMARE, false);
            put(foe, States::CONFUSED, false);
            work_out_stats(foe);
        }
        if (heals){
            co_await hurt(fight, true, -(was("POTION") ? 20 : was("SUPER_POTION") ? 50 : was("HYPER_POTION") ? 200 : full));
        }else if (was("X_ACCURACY")){
            put(foe, States::X_ACCURACY, true);
        }else if (was("GUARD_SPEC")){
            put(foe, States::MIST, true);
        }else if (was("DIRE_HIT")){
            put(foe, States::FOCUS_ENERGY, true);
        }else{
            const std::pair<const char*, int> STATS[] = {{"X_ATTACK", ATTACK}, {"X_DEFEND", DEFENSE}, {"X_SPEED", SPEED}, {"X_SPECIAL", SPECIAL_ATTACK}};
            for (const auto& [name, which] : STATS){
                if (was(name)){
                    fight.missed = false;
                    fight.effect_failed = false;
                    raise_stat(fight, which, false);
                    co_await stat_up_message(fight);
                }
            }
        }
        write_back(foe);
        draw_battle(fight);
        co_return true;
    }
    co_return false;
}


}
}

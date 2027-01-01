/*  BDSP AutoStory - Teams
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <iterator>
#include "PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP_AutoStoryTeams.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace AutoStoryTables;


namespace{

//  The place of a type in the chart; past its end for no type.
size_t type_index(std::string_view type){
    return static_cast<size_t>(std::find(std::begin(TYPES), std::end(TYPES), type) - std::begin(TYPES));
}

double one_type_factor(std::string_view attack, std::string_view type){
    const size_t row = type_index(attack);
    const size_t column = type_index(type);
    if (row >= std::size(TYPES) || column >= std::size(TYPES)){
        return 1;
    }
    return (TYPE_CHART[row][column] - '0') * 0.5;
}

template <typename Type>
Type by_starter(StarterChoice starter, Type turtwig, Type chimchar, Type piplup){
    switch (starter){
    case StarterChoice::TURTWIG:  return turtwig;
    case StarterChoice::CHIMCHAR: return chimchar;
    case StarterChoice::PIPLUP:   return piplup;
    }
    return Type();
}

//  0 for the move that `line` holds dearest; past the end for one that it does not keep.
size_t keep_rank(std::string_view line, std::string_view move){
    size_t rank = 0;
    for (const Keep& keep : KEEP){
        if (keep.line != line){
            continue;
        }
        if (keep.move == move){
            return rank;
        }
        rank++;
    }
    return rank;
}

}


double type_factor(std::string_view attack, const FoeMember& foe){
    if (!foe.immune.empty() && foe.immune == attack){
        return 0;
    }
    return one_type_factor(attack, foe.type1) * one_type_factor(attack, foe.type2);
}

std::optional<FoeMember> foe_species(std::string_view slug){
    for (const Species& species : SPECIES){
        if (species.slug == slug){
            return FoeMember{
                .species = species.slug,
                .type1 = species.type1,
                .type2 = species.type2,
                .immune = species.immune,
                .defense = species.defense,
                .special_defense = species.special_defense,
                .weight_power = species.weight_power,
                .level = 0,
            };
        }
    }
    return std::nullopt;
}

std::optional<StoryTrainer> story_trainer(int id, StarterChoice starter){
    for (const Rival& rival : RIVALS){
        if (id == rival.turtwig || id == rival.chimchar || id == rival.piplup){
            id = by_starter(starter, rival.turtwig, rival.chimchar, rival.piplup);
            break;
        }
    }
    for (const Trainer& trainer : TRAINERS){
        if (trainer.id != id){
            continue;
        }
        StoryTrainer ret{.name = trainer.name, .source = trainer.source, .boss = trainer.boss, .team = {}};
        for (int i = 0; i < trainer.members; i++){
            const Member& member = MEMBERS[trainer.first + i];
            FoeMember foe = foe_species(member.species).value_or(FoeMember{});
            foe.immune = member.immune;
            foe.level = member.level;
            ret.team.push_back(foe);
        }
        return ret;
    }
    return std::nullopt;
}


std::string_view starter_line(StarterChoice starter){
    switch (starter){
    case StarterChoice::TURTWIG:  return "turtwig";
    case StarterChoice::CHIMCHAR: return "chimchar";
    case StarterChoice::PIPLUP:   return "piplup";
    }
    return "";
}

const OwnForm* own_form(std::string_view line, int level){
    const OwnForm* ret = nullptr;
    for (const Own& form : OWN){
        if (form.line == line && (ret == nullptr || form.level <= level)){
            ret = &form;
        }
    }
    return ret;
}

int usual_hp(const OwnForm& form, int level){
    //  Half of what it can be born with.
    return (2 * form.hp + 15) * level / 100 + level + 10;
}

const StoryMove* story_move(std::string_view slug){
    for (const Move& move : MOVES){
        if (move.slug == slug){
            return &move;
        }
    }
    return nullptr;
}

std::vector<std::string> story_move_slugs(){
    std::vector<std::string> ret;
    for (const Move& move : MOVES){
        ret.emplace_back(move.slug);
    }
    return ret;
}

std::optional<size_t> move_to_forget(std::string_view line, const std::vector<std::string>& moves, std::string_view next){
    std::optional<size_t> last;
    size_t last_rank = 0;
    for (size_t i = 0; i < moves.size(); i++){
        const size_t rank = keep_rank(line, moves[i]);
        if (!last || rank > last_rank){
            last = i;
            last_rank = rank;
        }
    }
    return keep_rank(line, next) < last_rank ? last : std::nullopt;
}

std::string_view legendary_line(const std::vector<std::string>& moves){
    for (const std::string& move : moves){
        for (std::string_view own : {"flash-cannon", "roar-of-time", "iron-tail", "metal-claw", "metal-burst"}){
            if (move == own){
                return "dialga";
            }
        }
        for (std::string_view own : {"surf", "spacial-rend", "hydro-pump", "aqua-ring", "aqua-tail", "water-pulse"}){
            if (move == own){
                return "palkia";
            }
        }
    }
    return "";
}

std::optional<int> train_level(std::string_view checkpoint, StarterChoice starter){
    for (const TrainLevel& train : TRAIN_LEVELS){
        if (train.checkpoint == checkpoint){
            return by_starter(starter, train.turtwig, train.chimchar, train.piplup);
        }
    }
    return std::nullopt;
}

std::vector<std::string_view> battle_boosts(std::string_view checkpoint, StarterChoice starter){
    std::vector<std::string_view> ret;
    for (const Boosts& boosts : BOOSTS){
        if (boosts.checkpoint != checkpoint){
            continue;
        }
        const std::string_view* items = by_starter(starter, &boosts.turtwig[0], &boosts.chimchar[0], &boosts.piplup[0]);
        for (size_t i = 0; i < std::size(boosts.turtwig) && !items[i].empty(); i++){
            ret.push_back(items[i]);
        }
    }
    return ret;
}

std::optional<int> item_need(std::string_view checkpoint, std::string_view item, StarterChoice starter){
    for (const ItemNeed& need : ITEM_NEEDS){
        if (need.checkpoint == checkpoint && need.item == item){
            return by_starter(starter, need.turtwig, need.chimchar, need.piplup);
        }
    }
    return std::nullopt;
}

std::string_view recruit_at(std::string_view checkpoint, StarterChoice starter){
    for (const Recruit& recruit : RECRUITS){
        if (recruit.checkpoint == checkpoint){
            return by_starter(starter, recruit.turtwig, recruit.chimchar, recruit.piplup);
        }
    }
    return "";
}
bool has_recruit(StarterChoice starter){
    return std::any_of(std::begin(RECRUITS), std::end(RECRUITS), [&](const Recruit& recruit){
        return !by_starter(starter, recruit.turtwig, recruit.chimchar, recruit.piplup).empty();
    });
}



}
}
}

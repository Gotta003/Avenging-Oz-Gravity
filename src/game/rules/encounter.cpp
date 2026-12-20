//
// Created by gotta-franco on 12/20/26.
//
#include "game/rules/encounter.hpp"
#include <algorithm>
#include "game/model/game_data.hpp"

namespace {
    std::vector<std::string> pool(int act, EnemyType type) {
        std::vector<std::string> ids;
        for(const EnemyData& data : installed_enemy_defs()) {
            if(data.base.empty() && data.ascension==0 && data.act==act && data.type==type) {
                if(std::find(ids.begin(), ids.end(), data.id)==ids.end()) {
                    ids.push_back(data.id);
                }
            }
        }
        return ids;
    }
} //namespace

std::string enemy_for_ascension(const std::string& id, int ascension){
    std::string best=id;
    int best_level=0;
    for(const EnemyData& data : installed_enemy_defs()) {
        if(data.base==id && data.ascension<=ascension && data.ascension>best_level) {
            best=data.id;
            best_level=data.ascension;
        }
    }
    return best;
}

std::string roll_boss(int act, int ascension, std::mt19937 & rng, int* die) {
    const int roll=std::uniform_int_distribution<int>(1, 6)(rng);
    if(die) {
        *die=roll;
    }
    for(const std::string& id : pool(act, EnemyType::Boss)) {
        const std::vector<int>& dice= enemy_data(id).dice;
        if(std::find(dice.begin(), dice.end(), roll)!=dice.end()) {
            return enemy_for_ascension(id, ascension);
        }
    }
    return "";
}

std::vector<std::string> pick_encounter(Room room, int act, EncounterState& state, int player_count, int ascension, std::mt19937& rng) {
    if(room==Room::Boss) {
        const std::string boss=roll_boss(act, ascension, rng);
        return boss.empty() ? std::vector<std::string>{} : std::vector<std::string>{boss};
    }
    if(room==Room::Elite) {
        std::vector<std::string> elites=pool(act, EnemyType::Elite);
        if(elites.empty()) {
            return {};
        }
        return {
            enemy_for_ascension(elites[std::uniform_int_distribution<std::size_t>(0, elites.size()-1)(rng)], ascension)
        };
    }
    if(room!=Room::Monster) {
        return {};
    }

    std::vector<std::string> candidates=pool(state.monster_fights<EASY_FIGHTS ? 0 : act, EnemyType::Enemy);
    if(candidates.empty()) {
        candidates=pool(act, EnemyType::Enemy);
    }
    if(candidates.empty()) {
        return {};
    }
    std::shuffle(candidates.begin(), candidates.end(), rng);
    if(candidates.size()>1 && candidates.front()==state.last_first) {
        std::rotate(candidates.begin(), candidates.begin()+1, candidates.end());
    }
    std::vector<std::string> fight;
    for(int i=0; i<player_count; ++i) {
        fight.push_back(enemy_for_ascension(candidates[static_cast<std::size_t>(i)%candidates.size()], ascension));
    }
    state.last_first=candidates.front();
    ++state.monster_fights;
    return fight;
}
//
// Created by gotta-franco on 12/19/26.
//
#include "game/rules/intent.hpp"
#include <algorithm>
#include "game/model/game_data.hpp"

namespace {
    bool rolls(Behavior behavior){
        return behavior==Behavior::Roll || behavior==Behavior::RollShuffle || behavior==Behavior::RollPick;
    }
}

Enemy spawn_enemy(const EnemyData& data, int player_count, std::mt19937& rng) {
    Enemy enemy= make_enemy(data, player_count);
    const EnemyMode& mode=data.modes.front();
    if(data.behavior==Behavior::RollShuffle){
        std::shuffle(enemy.layout.begin(), enemy.layout.end(), rng);
    }
    else if(data.behavior==Behavior::RollPick && !mode.layouts.empty()){
        std::uniform_int_distribution<std::size_t> pick(0, mode.layouts.size()-1);
        enemy.layout=mode.layouts[pick(rng)];
    }
    if(!enemy.layout.empty()){
        set_intent(enemy, enemy.layout.front());
    }
    return enemy;
}

int choose_intents(std::vector<Enemy>& enemies, std::mt19937& rng, int forced_die){
    int die=0;
    for(Enemy& enemy : enemies){
        if(enemy.id.empty() || enemy.combatant.hp<=0){
            continue;
        }
        const EnemyData& data=enemy_data(enemy.id);
        if(rolls(data.behavior)) {
            if(die==0) {
                die=forced_die>0 ? forced_die : std::uniform_int_distribution<int>(1, 6)(rng);
            }
            if(!enemy.layout.empty()) {
                set_intent(enemy, enemy.layout[intent_index_for_die(enemy.layout.size(), die)]);
            }
        }
        else if (data.behavior==Behavior::Cycle) {
            const EnemyMode& mode=data.modes[enemy.mode];
            if(!mode.steps.empty()) {
                set_intent(enemy, mode.steps[enemy.step % mode.steps.size()].intent);
            }
        }
        else if (!enemy.layout.empty()) {
            set_intent(enemy, enemy.layout.front());
        }
    }
    return die;
}

void advance_enemy(Enemy& enemy) {
    if(enemy.id.empty()) {
        return;
    }
    const EnemyData& data= enemy_data(enemy.id);
    if(data.behavior!=Behavior::Cycle) {
        return;
    }
    const EnemyMode& mode=data.modes[enemy.mode];
    if(mode.steps.empty()) {
        return;
    }
    const CycleStep& done=mode.steps[enemy.step%mode.steps.size()];
    if(!done.jump_mode.empty()) {
        for(std::size_t i=0; i<data.modes.size(); ++i) {
            if(data.modes[i].name==done.jump_mode) {
                enemy.mode=i;
                enemy.step=0;
                return;
            }
        }
    }
    if(done.jump_step>0) {
        enemy.step=static_cast<std::size_t>(done.jump_step-1);
    }
    else {
        enemy.step=(enemy.step+1)%mode.steps.size();
    }
}

std::size_t intent_index_for_die(std::size_t count, int die) {
    const std::size_t face=static_cast<std::size_t>(std::clamp(die, 1, 6))-1;
    if(count>=3) {
        return face/2;
    }
    if(count==2) {
        return face/3;
    }
    return 0;
}
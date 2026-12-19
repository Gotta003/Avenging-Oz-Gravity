//
// Created by gotta-franco on 11/30/26.
//
#include "game/model/combatant.hpp"
#include "game/model/constants.hpp"
#include <algorithm>

Player make_warrior() {
    return Player{{WARRIOR_MAX_HP, WARRIOR_MAX_HP, 0}, START_ENERGY, make_starting_deck()};
}

Enemy make_enemy(const std::string& name, int hp, std::vector<Effect> action) {
    Combatant combatant{hp, hp, 0};
    combatant.block_cap=NO_BLOCK_LIMIT;
    return Enemy{combatant, name, std::move(action)};
}

void set_intent(Enemy& enemy, const Intent& intent) {
    enemy.action=intent.effects;
    if(intent.area){
        for(Effect& effect : enemy.action){
            if(effect.target==Target::TargetedPlayer) {
                effect.target=Target::AllPlayers;
            }
        }
    }
    enemy.act_last=intent.act_last;
}

Enemy make_enemy(const EnemyData& data, int player_count) {
    const std::size_t index=data.hp.size()==4 ? static_cast<std::size_t>(std::clamp(player_count, 1, 4))-1 : 0;
    Enemy enemy= make_enemy(data.name, data.hp[index]);
    enemy.id=data.id;
    enemy.boss=data.type==EnemyType::Boss;
    const EnemyMode& mode=data.modes.front();
    if (data.behavior==Behavior::Cycle) {
        if(!mode.steps.empty()) {
            set_intent(enemy, mode.steps.front().intent);
        }
    }
    else if (!mode.layouts.empty()) {
        enemy.layout=mode.layouts.front();
        if(!enemy.layout.empty()) {
            set_intent(enemy, enemy.layout.front());
        }
    }
    return enemy;
}
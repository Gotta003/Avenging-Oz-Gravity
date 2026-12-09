//
// Created by gotta-franco on 11/30/26.
//
#include "game/model/combatant.hpp"
#include "game/model/constants.hpp"
#include <utility>

Player make_warrior() {
    return Player{{WARRIOR_MAX_HP, WARRIOR_MAX_HP, 0}, START_ENERGY, make_starting_deck()};
}

Enemy make_enemy(const std::string& name, int hp, std::vector<Effect> action) {
    Combatant combatant{hp, hp, 0};
    combatant.block_cap=NO_BLOCK_LIMIT;
    return Enemy{combatant, name, std::move(action)};
}

Enemy make_enemy(const EnemyData& data) {
    const EnemyMode& mode=data.modes.front();
    const Intent* first=nullptr;
    if (!mode.steps.empty()) {
        first=&mode.steps.front().intent;
    }
    else if (!mode.layouts.empty() && !mode.layouts.front().empty()) {
        first=&mode.layouts.front().front();
    }
    std::vector<Effect> action;
    if (first!=nullptr) {
        action=first->effects;
        if (first->area) {
            for (Effect& effect : action) {
                if (effect.target==Target::TargetedPlayer) {
                    effect.target=Target::AllPlayers;
                }
            }
        }
    }
    return make_enemy(data.name, data.hp.front(), std::move(action));
}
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
    return Enemy{{hp, hp, 0}, name, std::move(action)};
}

Enemy make_slime() {
    return make_enemy("Slime", 12, {{EffectKind::Hits, 2, Target::AnyPlayer}});
}
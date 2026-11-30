//
// Created by gotta-franco on 11/30/26.
//
#include "game/combatant.hpp"
#include "game/constants.hpp"

Player make_warrior() {
    return Player{{WARRIOR_MAX_HP, WARRIOR_MAX_HP, 0}, START_ENERGY};
}

Enemy make_enemy(const std::string& name, int hp) {
    return Enemy{{hp, hp, 0}, name};
}
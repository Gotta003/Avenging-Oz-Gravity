//
// Created by gotta-franco on 12/1/26.
//
#include "game/rules/rules.hpp"
#include "game/model/constants.hpp"
#include <algorithm>

int calculate_damage(int base_hits, int strength, bool target_vulnerable) {
    int damage=base_hits+strength;
    if (damage<0) {
        damage=0;
    }
    if (target_vulnerable) {
        damage*=2;
    }
    return damage;
}
void take_damage(Combatant& target, int damage) {
    if (damage<=0) {
        return;
    }
    const int absorbed=std::min(target.block, damage);
    target.block-=absorbed;
    damage-=absorbed;
    target.hp=std::max(0, target.hp-damage);
}

void gain_block(Combatant& target, int amount) {
    target.block=std::min(target.block+amount, MAX_BLOCK);
}

void apply_vulnerable(Combatant& target, int amount) {
    target.vulnerable=std::min(target.vulnerable+amount, MAX_VULNERABILITY);
}

void resolve_attack(Combatant& attacker, Combatant& target, int base_hits) {
    int damage=calculate_damage(base_hits, attacker.strength, target.vulnerable>0);
    take_damage(target, damage);
    if (target.vulnerable>0) {
        target.vulnerable-=1;
    }
}
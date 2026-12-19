//
// Created by gotta-franco on 12/1/26.
//
#include "game/rules/rules.hpp"
#include "game/model/constants.hpp"
#include <algorithm>

int calculate_damage(int base_hits, int strength, bool target_vulnerable, bool attacker_weak) {
    int damage=base_hits+strength;
    const bool cancel=attacker_weak && target_vulnerable;
    if (attacker_weak && !cancel) {
        --damage;
    }
    if (damage<0) {
        damage=0;
    }
    if (target_vulnerable && !cancel) {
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
    if(damage>0) {
        target.lost_hp=true;
    }
    target.hp=std::max(0, target.hp-damage);
}

void lose_hp(Combatant& target, int amount) {
    if (amount<=0) {
        return;
    }
    target.lost_hp=true;
    target.hp=std::max(0, target.hp-amount);
}

void gain_block(Combatant& target, int amount) {
    target.block=std::min(target.block+amount, target.block_cap);
}

void double_block(Combatant& target) {
    target.block=std::min(target.block*2, target.block_cap);
}

void gain_strength(Combatant& target, int amount) {
    target.strength=std::min(target.strength+amount, MAX_STRENGTH);
}

void lose_strength(Combatant& target, int amount) {
    target.strength=std::max(target.strength-amount, 0);
}

void double_strength(Combatant& target) {
    target.strength=std::min(target.strength*2, MAX_STRENGTH);
}

void apply_vulnerable(Combatant& target, int amount) {
    target.vulnerable=std::min(target.vulnerable+amount, MAX_VULNERABILITY);
}

void apply_weak(Combatant& target, int amount) {
    target.weak=std::min(target.weak+amount, MAX_WEAK);
}

void resolve_attack(Combatant& attacker, Combatant& target, int base_hits, bool use_strength) {
    int damage=calculate_damage(base_hits, use_strength ? attacker.strength : 0, target.vulnerable>0, attacker.weak>0);
    take_damage(target, damage);
    if (target.vulnerable>0) {
        --target.vulnerable;
    }
}
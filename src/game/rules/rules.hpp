#pragma once
#include "game/model/combatant.hpp"

int  calculate_damage(int base_hits, int strength, bool target_vulnerable, bool attacker_weak=false);
void take_damage(Combatant& target, int damage);
void lose_hp(Combatant& target, int amount);
void gain_block(Combatant& target, int amount);
void double_block(Combatant& target);
void gain_strength(Combatant& target, int amount);
void lose_strength(Combatant& target, int amount);
void double_strength(Combatant& target);
void apply_vulnerable(Combatant& target, int amount);
void apply_weak(Combatant& target, int amount);
void resolve_attack(Combatant& attacker, Combatant& target, int base_hits, bool use_strength=true);
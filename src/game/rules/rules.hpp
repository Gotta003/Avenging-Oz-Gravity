#include "game/model/combatant.hpp"

int  calculate_damage(int base_hits, int strength, bool target_vulnerable);
void take_damage(Combatant& target, int damage);
void gain_block(Combatant& target, int amount);
void apply_vulnerable(Combatant& target, int amount);
void resolve_attack(Combatant& attacker, Combatant& target, int base_hits);
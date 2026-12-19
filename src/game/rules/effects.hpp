#pragma once
#include "game/model/card.hpp"
#include "game/model/combatant.hpp"
#include "game/rules/env.hpp"
#include <vector>

void apply_effect(const Effect& effect, Combatant& source, const std::vector<Combatant*>& target, bool use_strength=true);

void apply_effects(const std::vector<Effect>& effects, Combatant& source, std::vector<Player>& players, std::vector<Enemy>& enemies, int chosen_index, const Env& env, int x=0);
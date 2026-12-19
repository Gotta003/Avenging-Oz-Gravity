#pragma once
#include "game/model/combatant.hpp"
#include "game/rules/env.hpp"
#include <vector>

enum class PlayResult {Ok, InvalidCard, NotEnoughEnergy, MissingTarget, InvalidTarget, Unplayable, ConditionNotMet};

int effective_cost(const Player& palyer, const CardInstance& card);

PlayResult can_play(const Player& player, int hand_index);

PlayResult play_card(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, int hand_index, int target_index, const Env& env);
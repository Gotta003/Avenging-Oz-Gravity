#pragma once
#include <cstddef>
#include <random>
#include <vector>
#include "game/model/combatant.hpp"
#include "game/model/potion_data.hpp"
#include "game/rules/env.hpp"

enum class PotionResult {Ok, InvalidSlot, Passive, ConditionNotMet, MissingTarget, InvalidTarget};
bool is_passive_potion(const PotionData& potion);
PotionResult can_use_potion(const Player& player, const std::vector<Player>& players, std::size_t slot, const Env* env=nullptr);
PotionResult use_potion(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, std::size_t slot, int target_index, const Env& env);
bool give_potion(Player& player, std::size_t potion);
bool give_random_potion(Player& player, std::mt19937& rng);
int award_potions(std::vector<Player>& players, int count, std::mt19937& rng);
void save_fallen_players(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
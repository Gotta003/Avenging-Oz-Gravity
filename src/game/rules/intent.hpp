#pragma once
#include <random>
#include <vector>
#include "game/model/combatant.hpp"

Enemy spawn_enemy(const EnemyData& data, int player_count, std::mt19937& rng);
int choose_intents(std::vector<Enemy>& enemies, std::mt19937& rng, int forced_die=0);
void advance_enemy(Enemy& enemy);
std::size_t intent_index_for_die(std::size_t count, int die);
#pragma once
#include "game/model/combatant.hpp"
#include "game/rules/env.hpp"
#include <random>
#include <vector>

void start_player_turn(Player& player, std::mt19937& rng);
void end_player_turn(Player& player);
void enemy_turn(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
bool is_won(const std::vector<Enemy>& enemies);
bool is_lost(const std::vector<Player>& players);
int start_round(std::vector<Player>& players, std::vector<Enemy>& enemies, std::mt19937& rng);
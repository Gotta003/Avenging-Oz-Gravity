#pragma once
#include <random>
#include <string>
#include <vector>
#include "game/model/combatant.hpp"

inline constexpr int RECRUITS_PER_ROW=3;

bool in_row(const Enemy& enemy, std::size_t row);
int target_player_for(const Enemy& enemy, const std::vector<Player>& players);
std::vector<Enemy> place_enemies(const std::vector<std::string>& ids, int player_count, std::mt19937& rng);
Enemy summoned_enemy(const std::string& id, const Enemy& summoner, int player_count, std::mt19937& rng);
bool is_active(const Enemy& enemy);
void leave_combat(Enemy& enemy, std::vector<Enemy>& enemies);
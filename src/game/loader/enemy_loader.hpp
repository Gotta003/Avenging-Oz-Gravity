#pragma once
#include <string>
#include <vector>
#include "game/loader/csv.hpp"
#include "game/model/card_data.hpp"
#include "game/model/enemy_data.hpp"

std::vector<EnemyData> load_enemies(const CsvTable& table);
std::vector<EnemyData> read_enemies(const std::string& path);
void check_enemy_cards(const std::vector<EnemyData>& enemies, const std::vector<CardData>& cards, const std::string& enemies_source);
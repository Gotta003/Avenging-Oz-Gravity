#pragma once
#include <string>
#include <vector>
#include "game/loader/csv.hpp"
#include "game/model/potion_data.hpp"

std::vector<PotionData> load_potions(const CsvTable& table);
std::vector<PotionData> read_potions(const std::string& path);
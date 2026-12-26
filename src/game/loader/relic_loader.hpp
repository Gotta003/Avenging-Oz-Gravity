#pragma once
#include <string>
#include <vector>
#include "game/loader/csv.hpp"
#include "game/model/relic_data.hpp"

std::vector<RelicData> load_relics(const CsvTable& table);
std::vector<RelicData> read_relics(const std::string& path);
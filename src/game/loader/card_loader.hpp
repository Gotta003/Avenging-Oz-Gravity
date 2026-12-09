#pragma once
#include <string>
#include <vector>
#include "game/loader/csv.hpp"
#include "game/model/card_data.hpp"

std::vector<CardData> load_cards(const CsvTable& table);
std::vector<CardData> read_cards(const std::string& path);
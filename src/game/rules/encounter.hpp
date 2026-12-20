#pragma once
#include <random>
#include <string>
#include <vector>

#include "game/rules/map.hpp"

constexpr int EASY_FIGHTS=1;

struct EncounterState {
    int monster_fights=0;
    std::string last_first;
};

std::string enemy_for_ascension(const std::string& id, int ascension);
std::string roll_boss(int act, int ascension, std::mt19937 & rng, int* die= nullptr);
std::vector<std::string> pick_encounter(Room room, int act, EncounterState& state, int player_count, int ascension, std::mt19937& rng);
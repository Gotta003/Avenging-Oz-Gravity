#pragma once
#include <cstddef>
#include <functional>
#include <random>
#include <vector>
#include "game/model/combatant.hpp"

enum class Pile {Discard, Exhaust};

struct DieState {
    int value=0;
    bool open=false;
};

struct Env {
    std::mt19937& rng;
    std::function<std::vector<std::size_t>(const Player&, std::size_t count)> choose_cards;
    std::function<std::size_t(const Player&, Pile)> choose_pile_card;
    std::function<int(const Player&)> choose_row;
    std::function<int(const Player&)> choose_enemy;
    int* coins=nullptr;
    std::function<std::vector<std::size_t>(const Player&, std::size_t max)> choose_up_to_cards;
    DieState* die= nullptr;
    std::function<std::vector<std::size_t>(const Player&, std::vector<CardInstance>& top)> scry;
    std::function<std::size_t(const Player&, std::size_t count)> choose_option;
    std::function<std::size_t(const Player&, const std::vector<std::size_t>& relic_slots)> choose_relic;
    std::function<std::vector<std::size_t>(const Player&, std::size_t count, const std::vector<std::size_t>& candidates)> choose_deck_cards;
    std::function<int(const Player&, const std::vector<CardId>& offers)> choose_reward_card;
    std::function<bool(const Player&, const std::string& what, int price)> confirm_purchase;
};

inline std::vector<std::size_t> choose_first_cards(const Player&, std::size_t count) {
    std::vector<std::size_t> indexes;
    for (std::size_t i=0; i<count; ++i) {
        indexes.push_back(i);
    }
    return indexes;
}
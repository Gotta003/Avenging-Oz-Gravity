#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "game/model/combatant.hpp"
#include "game/model/effect.hpp"
#include "game/rules/env.hpp"
#include "game/rules/relics.hpp"
#include "game/rules/rewards.hpp"

struct RunContext {
    std::vector<Player>& players;
    std::vector<CardPool>& pools;
    const Env& env;
};

bool can_upgrade(const CardInstance& card);
std::vector<std::size_t> upgrade_candidates(const Player& player, const std::string& filter);
bool upgrade_card(Player& player, std::size_t index, const Env& env);
std::size_t add_card_to_deck(std::size_t player, const CardInstance& card, RunContext& run);
int gain_curses(std::size_t player, int count, RunContext& run);
int remove_cards(std::size_t player, int count, RunContext& run);
int transform_cards(std::size_t player, int count, RunContext& run);
bool card_reward(std::size_t player, bool rare_only, std::size_t choices, RunContext& run);
bool obtain_relic(std::size_t player, std::size_t relic, RunContext& run);
int obtain_random_relics(std::size_t player, int count, RunContext& run);
void run_deck_effect(const Effect& effect, Player& owner, std::size_t slot, const RelicContext& context, RunContext& run);
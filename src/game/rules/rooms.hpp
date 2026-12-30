#pragma once
#include <cstddef>
#include <random>
#include <vector>
#include "game/model/combatant.hpp"
#include "game/rules/deck_ops.hpp"
#include "game/rules/map.hpp"

//Campfire
struct RestOptions {
    bool rest=true;
    bool smith=true;
};
RestOptions rest_options(const Player& player);

enum class RestResult {Ok, NotAllowed, NothingToUpgrade, Cancelled};
RestResult rest_heal(std::size_t player, RunContext& run);
RestResult rest_smith(std::size_t player, RunContext& run);
//Events
void enter_event_room(RunContext& run);
//Path
bool has_path_freedom(const std::vector<Player>& players);
std::vector<const MapNode*> free_path_choices(const GameMap& map, const MapNode* from);
void spend_path_freedom(RunContext& run);
//Merchant
struct Merchant {
    std::vector<std::size_t> relics;
    std::vector<std::size_t> potions;
    std::vector<bool> relic_sold;
    std::vector<bool> potion_sold;
    std::vector<bool> removed;
};
enum class ShopResult {Ok, InvalidSlot, Sold, NotEnoughCoins, NoRoom, NotAvailable, AlreadyUsed, Cancelled};

Merchant make_merchant(const std::vector<Player>& players, std::mt19937& rng);
int relic_price(const Merchant& merchant, std::size_t slot);
int potion_price(const Merchant& merchant, std::size_t slot);
int card_price(Rarity rarity);
ShopResult buy_relic(Merchant& merchant, std::size_t player, std::size_t slot, RunContext& run);
ShopResult buy_potion(Merchant& merchant, std::size_t player, std::size_t slot, RunContext& run);
ShopResult buy_card(std::size_t player, Rarity rarity, RunContext& run, CardId* bought=nullptr);
ShopResult buy_card_removal(Merchant& merchant, std::size_t player, RunContext& run);
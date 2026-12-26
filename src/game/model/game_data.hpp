#pragma once
#include <string>
#include <vector>
#include "game/model/card.hpp"
#include "game/model/card_data.hpp"
#include "game/model/enemy_data.hpp"
#include "game/model/potion_data.hpp"
#include "game/model/relic_data.hpp"

struct GameData {
    std::vector<CardData> cards;
    std::vector<EnemyData> enemies;
    std::vector<PotionData> potions;
    std::vector<RelicData> relics;
};

void check_starter_cards(const std::vector<CardData>& cards);
void install_game_data(GameData data);
const GameData& game_data();
const std::vector<CardDef>& installed_card_defs();
CardId card_id(const std::string& key);
const EnemyData& enemy_data(const std::string& id);
const std::vector<EnemyData>& installed_enemy_defs();
const std::vector<PotionData>& installed_potions();
std::size_t potion_index(const std::string& id);
const std::vector<RelicData>& installed_relics();
std::size_t relic_index(const std::string& id);
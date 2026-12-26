//
// Created by gotta-franco on 12/9/26.
//
#include "game/loader/game_loader.hpp"
#include <stdexcept>
#include <filesystem>
#include "game/loader/card_loader.hpp"
#include "game/loader/data_error.hpp"
#include "game/loader/enemy_loader.hpp"
#include "game/loader/potion_loader.hpp"
#include "game/loader/relic_loader.hpp"

GameData read_game_data(const std::string& directory) {
    GameData data;
    const std::string cards_path=directory+"/cards.csv";
    const std::string enemies_path=directory+"/enemies.csv";
    data.cards=read_cards(cards_path);
    try {
        check_starter_cards(data.cards);
    }
    catch (const std::invalid_argument& error) {
        throw DataError(cards_path, 0, "id", error.what());
    }
    data.enemies=read_enemies(enemies_path);
    check_enemy_cards(data.enemies, data.cards, enemies_path);
    const std::string potion_path=directory+"/potions.csv";
    if(std::filesystem::exists(potion_path)) {
        data.potions= read_potions(potion_path);
    }
    const std::string relic_path=directory+"/relics.csv";
    if(std::filesystem::exists(relic_path)) {
        data.relics= read_relics(relic_path);
    }
    return data;
}
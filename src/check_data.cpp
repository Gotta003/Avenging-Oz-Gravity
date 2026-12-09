//
// Created by gotta-franco on 12/9/26.
//
#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

#include <iostream>
#include "game/loader/card_loader.hpp"
#include "game/loader/enemy_loader.hpp"

int main(int argc, char** argv) {
    const std::string cards_path=argc>1 ? argv[1] : std::string(DATA_DIR)+"/cards.csv";
    const std::string enemies_path=argc>2 ? argv[2] : std::string(DATA_DIR)+"/enemies.csv";
    try {
        const std::vector<CardData> cards=read_cards(cards_path);
        std::cout << cards_path << ": " << cards.size() << " cards ok\n";
        const std::vector<EnemyData> enemies=read_enemies(enemies_path);
        check_enemy_cards(enemies, cards, enemies_path);
        std::cout << enemies_path << ": " << enemies.size() << " enemies ok\n";
    }
    catch (const std::exception& error) {
        std::cout << "ERROR " << error.what() << "\n";
        return 1;
    }
    return 0;
}
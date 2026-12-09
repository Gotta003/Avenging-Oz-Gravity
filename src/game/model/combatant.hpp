#pragma once
#include <string>
#include "game/model/deck.hpp"
#include "game/model/constants.hpp"
#include "game/model/enemy_data.hpp"

struct Combatant {
    int hp=WARRIOR_MAX_HP;
    int max_hp=WARRIOR_MAX_HP;
    int block=0;
    int strength=0;
    int vulnerable=0;
    int weak=0;
    int block_cap=MAX_BLOCK;
};

struct Player {
    Combatant combatant;
    int energy=0;
    Deck deck;
};

struct Enemy {
    Combatant combatant;
    std::string name;
    std::vector<Effect> action;
};

Player make_warrior();
Enemy make_enemy(const std::string& name, int hp, std::vector<Effect> action={});
Enemy make_enemy(const EnemyData& data);
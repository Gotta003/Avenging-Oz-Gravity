#pragma once
#include <string>
#include "game/model/deck.hpp"
#include "game/model/constants.hpp"

struct Combatant {
    int hp=WARRIOR_MAX_HP;
    int max_hp=WARRIOR_MAX_HP;
    int block=0;
    int strength=0;
    int vulnerable=0;
};

struct Player {
    Combatant combatant;
    int energy;
    Deck deck;
};

struct Enemy {
    Combatant combatant;
    std::string name;
    std::vector<Effect> action;
};

Player make_warrior();
Enemy make_enemy(const std::string& name, int hp, std::vector<Effect> action={});
Enemy make_slime();
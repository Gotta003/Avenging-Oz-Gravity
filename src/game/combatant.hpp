#pragma once
#include <string>
#include <vector>

enum class Status {Strength, Vulnerable};

struct Combatant {
    int hp;
    int max_hp;
    int block;
    int strength=0;
    int vulnerable=0;
    std::vector<Status> status;
};

struct Player {
    Combatant combatant;
    int energy;
};

struct Enemy {
    Combatant combatant;
    std::string name;
};

Player make_warrior();
Enemy make_enemy(const std::string& name, int hp);
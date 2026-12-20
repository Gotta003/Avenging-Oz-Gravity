#pragma once
#include <string>
#include <vector>
#include "game/model/card.hpp"
#include "game/model/deck.hpp"
#include "game/model/constants.hpp"
#include "game/model/enemy_data.hpp"

struct Combatant {
    int hp=0;
    int max_hp=0;
    int block=0;
    int strength=0;
    int vulnerable=0;
    int weak=0;
    int block_cap=MAX_BLOCK;
    bool lost_hp=false;
};

struct Trigger {
    Effect effect;
    bool once=false;
};

struct Player {
    Combatant combatant;
    int energy=0;
    Deck deck;
    bool draw_blocked=false;
    std::vector<Trigger> triggers;
    bool retain_block=false;
    bool corruption=false;
    bool replay_attack=false;
    bool replay_skill=false;
    int cards_played=0;
    int max_hp_lost=0;
    std::vector<std::size_t> potions;
    int reflect=0;
};

struct Enemy {
    Combatant combatant;
    std::string name;
    std::vector<Effect> action;
    bool act_last=false;
    std::string id;
    std::size_t mode=0;
    std::vector<Intent> layout;
    std::size_t step=0;
    std::size_t row=0;
    bool boss=false;
    bool left=false;
    bool first_hit_used=false;
    bool death_handled=false;
    bool acted=false;
    std::vector<std::string> abilities;
};

Player make_warrior();
Enemy make_enemy(const std::string& name, int hp, std::vector<Effect> action={});
Enemy make_enemy(const EnemyData& data, int player_count=1);
void set_intent(Enemy& enemy, const Intent& intent);
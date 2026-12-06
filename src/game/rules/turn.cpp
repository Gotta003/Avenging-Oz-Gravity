//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/turn.hpp"
#include "game/model/constants.hpp"
#include "game/rules/effects.hpp"

namespace {
    int first_living_player(const std::vector<Player>& players) {
        for (std::size_t i=0; i<players.size(); ++i) {
            if (players[i].combatant.hp>0) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
}

void start_player_turn(Player& player, std::mt19937& rng) {
    player.energy=START_ENERGY;
    player.combatant.block=0;
    player.deck.draw(DRAW_COUNT, rng);
}

void end_player_turn(Player& player) {
    player.deck.discard_hand();
}

void enemy_turn(std::vector<Player>& players, std::vector<Enemy>& enemies) {
    //1. Remove enemy Block
    for (Enemy& enemy : enemies) {
        enemy.combatant.block=0;
    }
    //2. Enemy actions in lsit order
    for (Enemy& enemy : enemies) {
        if (is_lost(players)) {
            return;
        }
        if (enemy.combatant.hp<=0) {
            continue;
        }
        const int target=first_living_player(players);
        apply_effects(enemy.action, enemy.combatant, players, enemies, target);
    }
}

bool is_won(const std::vector<Enemy>& enemies) {
    for (const Enemy& enemy : enemies) {
        if (enemy.combatant.hp>0) {
            return false;
        }
    }
    return true;
}

bool is_lost(const std::vector<Player>& players) {
    for (const Player& player : players) {
        if (player.combatant.hp<=0) {
            return true;
        }
    }
    return false;
}
//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/turn.hpp"
#include "game/model/constants.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/board.hpp"

void start_player_turn(Player& player, std::mt19937& rng) {
    player.energy=START_ENERGY;
    player.combatant.block=0;
    player.draw_blocked=false;
    player.deck.draw(DRAW_COUNT, rng);
}

void end_player_turn(Player& player) {
    for (std::size_t i=0; i<player.deck.hand().size();) {
        if (get_card_def(player.deck.hand()[i].id).keywords.ethereal) {
            player.deck.exhaust(player.deck.take_from_hand(i));
        }
        else {
            ++i;
        }
    }
    player.deck.discard_hand();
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

void enemy_turn(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    //1. Remove enemy Block
    for (Enemy& enemy : enemies) {
        enemy.combatant.block=0;
    }
    //2. Enemy actions in list order
    std::vector<Enemy> arrivals;
    const std::size_t acting=enemies.size();
    for(const bool last_pass: {false, true}) {
        for(std::size_t i=0; i<acting; ++i) {
            Enemy& enemy=enemies[i];
            if(is_lost(players)) {
                break;
            }
            if(!is_active(enemy) || enemy.act_last!=last_pass) {
                continue;
            }
            apply_effects(enemy.action, enemy.combatant, players, enemies, target_player_for(enemy, players), env);
            for(const Effect& effect : enemy.action) {
                if(effect.kind==EffectKind::Summon) {
                    arrivals.push_back(summoned_enemy(effect.text, enemy, static_cast<int>(players.size()), env.rng));
                }
            }
            for(const Effect& effect : enemy.action) {
                if(effect.kind==EffectKind::Leave) {
                    leave_combat(enemy, enemies);
                    break;
                }
            }
            advance_enemy(enemy);
        }
    }
    for(Enemy& arrival : arrivals) {
        enemies.push_back(arrival);
    }
}

int start_round(std::vector<Player>& players, std::vector<Enemy>& enemies, std::mt19937& rng) {
    for(Player& player : players){
        start_player_turn(player, rng);
    }
    return choose_intents(enemies, rng);
}
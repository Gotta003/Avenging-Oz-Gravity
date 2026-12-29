//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/turn.hpp"
#include <algorithm>
#include "game/model/constants.hpp"
#include "game/rules/board.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/events.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/board.hpp"
#include "game/rules/events.hpp"
#include "game/rules/relics.hpp"

namespace {
    void begin_turn(Player &player) {
        player.energy = player.retain_energy ? std::min(player.energy+START_ENERGY, MAX_ENERGY) : START_ENERGY;
        if (!player.retain_block && !player.retain_block_once) {
            player.combatant.block = 0;
        }
        player.retain_block_once=false;
        player.draw_blocked = false;
        player.reflect = 0;
        player.cards_played=0;
    }

    void end_of_turn_cleanup(Player& player) {
        player.replay_attack=false;
        player.replay_skill=false;
        player.combatant.max_hp+=player.max_hp_lost;
        player.max_hp_lost=0;
    }
} //namespace

void start_player_turn(Player& player, std::mt19937& rng) {
    begin_turn(player);
    player.deck.draw(DRAW_COUNT, rng);
}

void start_player_turn(Player& player, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    begin_turn(player);
    draw_cards(player, DRAW_COUNT, players, enemies, env);
    fire_event(Prefix::StartOfTurn, player, players, enemies, env);
    fire_relics(RelicEvent::StartOfTurn, player, players, enemies, env);
}

void end_player_turn(Player& player) {
    end_of_turn_cleanup(player);
    for (std::size_t i=0; i<player.deck.hand().size();) {
        if (get_card_def(player.deck.hand()[i].id).keywords.ethereal) {
            player.deck.exhaust(player.deck.take_from_hand(i));
        }
        else {
            ++i;
        }
    }
    if(!player.retain_hand) {
        player.deck.discard_hand();
    }
    player.retain_hand=false;
}

void end_player_turn(Player& player, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    end_of_turn_cleanup(player);
    collect_hand_end_effects(player);
    std::vector<CardInstance> ethereal;
    for(std::size_t i=0; i<player.deck.hand().size();) {
        if(get_card_def(player.deck.hand()[i].id).keywords.ethereal) {
            ethereal.push_back(player.deck.take_from_hand(i));
        }
        else {
            ++i;
        }
    }
    for(const CardInstance& card : ethereal) {
        exhaust_card(player, card, players, enemies, env);
    }
    if(!player.retain_hand) {
        player.deck.discard_hand();
    }
    player.retain_hand=false;
    process_deaths(players, enemies, env);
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
    end_of_round(players, enemies, env);
    std::vector<bool> shifted(enemies.size(), false);
    for(std::size_t i=0; i<enemies.size(); ++i) {
        if(is_active(enemies[i])) {
            shifted[i]=start_of_turn_shift(enemies[i]);
        }
    }
    for(Enemy& enemy : enemies) {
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
            if(!is_active(enemy) || enemy.act_last!=last_pass || shifted[i]) {
                continue;
            }
            enemy.acted=true;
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
            process_deaths(players, enemies, env);
        }
    }
    for(Enemy& arrival : arrivals) {
        enemies.push_back(arrival);
    }
}

int start_round(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    for(Player& player : players){
        start_player_turn(player, players, enemies, env);
    }
    int die= choose_intents(enemies, env.rng);
    if(die==0 && has_dice_relics(players)) {
        die=std::uniform_int_distribution<int>(1, 6)(env.rng);
    }
    if(env.die) {
        env.die->value=die;
        env.die->open=die>0;
    }
    else {
        fire_dice_relics(players, enemies, env, die);
    }
    return die;
}

int start_round(std::vector<Player>& players, std::vector<Enemy>& enemies, std::mt19937& rng) {
    return start_round(players, enemies, Env{rng, choose_first_cards});
}

int end_die_phase(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    if(!env.die || !env.die->open) {
        return 0;
    }
    env.die->open=false;
    fire_dice_relics(players, enemies, env, env.die->value);
    return env.die->value;
}
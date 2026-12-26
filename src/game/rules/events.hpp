#pragma once
#include <vector>
#include "game/model/combatant.hpp"
#include "game/rules/env.hpp"

void exhaust_card(Player& owner, const CardInstance& card, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void draw_cards(Player& owner, int count, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void run_owner_effect(const Effect& effect, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void fire_event(Prefix event, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
bool card_resolved(Player& owner, const CardInstance& card);
void collect_hand_end_effects(Player& owner);
void end_of_round(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void after_player_attack_hit(Enemy& enemy, int hp_before, Player& attacker, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void after_card_played(Player& actor, CardType type, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
bool start_of_turn_shift(Enemy& enemy);
void process_deaths(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
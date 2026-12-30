#pragma once
#include <cstddef>
#include <vector>
#include "game/model/combatant.hpp"
#include "game/model/relic_data.hpp"
#include "game/rules/env.hpp"

bool owns_relic(const Player& player, std::size_t relic);
void purge_relics(Player& player);
bool give_relic(Player& player, std::size_t relic);
bool has_relic_rule(const Player& player, EffectKind kind);
void begin_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void finish_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void reset_room_relics(std::vector<Player>& players);

struct RunContext;

struct RelicContext {
    bool strike=false;
    bool cost_zero=false;
    int added_index=-1;
    std::size_t only_slot=static_cast<std::size_t>(-1);
    RunContext* run= nullptr;
};

void fire_relics(RelicEvent event, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, const RelicContext& context={});
void enforce_hp_caps(std::vector<Player>& players);
void fire_dice_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, int die);
bool has_dice_relics(const std::vector<Player>& players);

enum class RelicResult {Ok, InvalidSlot, NotActivated, NoUsesLeft, ConditionNotMet, NotYet, MissingTarget, InvalidTarget};

RelicResult can_use_relic(const Player& player, std::size_t slot, const Env& env);
RelicResult use_relic(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, std::size_t slot, int target_index, const Env& env);
bool die_is_open(const Env& env);
void reroll_die(std::vector<Enemy>& enemies, const Env& env);
void shift_die(std::vector<Enemy>& enemies, const Env& env, int delta);
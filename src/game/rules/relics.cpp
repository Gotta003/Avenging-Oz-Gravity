//
// Created by gotta-franco on 12/26/26.
//
#include "game/rules/relics.hpp"
#include <algorithm>
#include <random>
#include "game/model/game_data.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/events.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/targeting.hpp"

namespace {
    int g_round_die=0;

    const RelicData& data_of(const RelicState& state) {
        return installed_relics()[state.relic];
    }

    void scry(Player& owner, int count, const Env& env) {
        const std::size_t size=owner.deck.draw_pile().size();
        const std::size_t seen=std::min(static_cast<std::size_t>(std::max(count, 0)), size);
        if(seen==0 || !env.scry) {
            return;
        }
        std::vector<CardInstance> top;
        for(std::size_t i=0; i<seen; ++i) {
            top.push_back(owner.deck.draw_pile()[size-1-i]);
        }
        std::vector<std::size_t> discard=env.scry(owner, top);
        std::sort(discard.begin(), discard.end());
        discard.erase(std::unique(discard.begin(), discard.end()), discard.end());
        if(!discard.empty() && discard.back()>=seen) {
            return;
        }
        for(const std::size_t index : discard) {
            owner.deck.add_to_discard(owner.deck.take_from_draw_pile(size-1-index));
        }
    }

    void run_relic_effect(const Effect& effect, Player& owner, std::size_t slot, int target_index, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        const int amount=effect.amount.value();
        const int repeat=std::max(effect.repeat.value(), 1);
        switch (effect.kind) {
            case EffectKind::Scry:
                scry(owner, amount, env);
                break;
        }
    }

    void run_trigger(Player& owner, std::size_t slot, const RelicTrigger& trigger, int target_index, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        if(trigger.choices.empty()) {
            return;
        }
        std::size_t option=0;
        if(trigger.choices.size()>1 && env.choose_option) {
            const std::size_t answer=env.choose_option(owner, trigger.choices.size());
            if(answer<trigger.choices.size()) {
                option=answer;
            }
        }
        for(const Effect& effect : trigger.choices[option]) {
            if(effect.prefix==Prefix::EndOfTurn || effect.prefix==Prefix::AfterAttack) {
                owner.triggers.push_back(Trigger{effect, true});
            }
            else {
                run_relic_effect(effect, owner, slot, target_index, players, enemies, env);
            }
        }
    }

    void fire_dice_triggers_of(Player& owner, std::size_t slot, int face, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        const RelicData& data=data_of(owner.relics[slot]);
        for(const RelicTrigger& trigger : data.triggers) {
            if(trigger.event==RelicEvent::Dice && (trigger.dice_mask & (1u<<face))) {
                run_trigger(owner, slot, trigger, -1, players, enemies, env);
            }
        }
    }
} //namespace

bool owns_relic(const Player& player, std::size_t relic);
bool give_relic(Player& player, std::size_t relic);
bool has_relic_rule(const Player& player, EffectKind kind);
void begin_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void finish_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);
void reset_room_relics(std::vector<Player>& players);
void fire_relics(RelicEvent event, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, const RelicContext& context);
void enforce_hp_caps(std::vector<Player>& players);
void fire_dice_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, int die) {
    if(die<1||die>6) {
        return;
    }
    g_round_die=die;
    for(Player& player : players) {
        if(player.combatant.hp<=0) {
            continue;
        }
        for(std::size_t slot=0; slot<player.relics.size(); ++slot) {
            fire_dice_triggers_of(player, slot, die, players, enemies, env);
        }
    }
    g_round_die=0;
    enforce_hp_caps(players);
    process_deaths(players, enemies, env);
}
bool has_dice_relics(const std::vector<Player>& players);
RelicResult can_use_relic(const Player& player, std::size_t slot, const Env& env);
RelicResult use_relic(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, std::size_t slot, int target_index, const Env& env);
bool die_is_open(const Env& env);
void reroll_die(std::vector<Enemy>& enemies, const Env& env);
void shift_die(std::vector<Enemy>& enemies, const Env& env, int delta);
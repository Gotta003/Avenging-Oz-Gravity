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
#include "game/rules/deck_ops.hpp"
#include "game/rules/potions.hpp"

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

    void fire_dice_triggers_of(Player& owner, std::size_t slot, int face, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env);

    const RelicContext NO_CONTEXT;

    void offer_purchase(Player& owner, bool potion, const Env& env, std::vector<Player>& players) {
        if(!env.coins || !env.confirm_purchase) {
            return;
        }
        if(potion) {
            const std::size_t count=installed_potions().size();
            if(count==0) {
                return;
            }
            const std::size_t pick=std::uniform_int_distribution<std::size_t>(0, count-1)(env.rng);
            const PotionData& data=installed_potions()[pick];
            if(data.price<0 || *env.coins<data.price || owner.potions.size()>=static_cast<std::size_t>(POTION_SLOTS)) {
                return;
            }
            if(has_relic_rule(owner, EffectKind::NoPotions) || !env.confirm_purchase(owner, data.name, data.price)) {
                return;
            }
            if(give_potion(owner, pick)) {
                *env.coins-=data.price;
            }
            return;
        }
        std::vector<std::size_t> pool;
        for(std::size_t r=0; r<installed_relics().size(); ++r) {
            const RelicData& data=installed_relics()[r];
            if(data.price<0 || data.rarity==RelicRarity::Boss || data.rarity==RelicRarity::Starter) {
                continue;
            }
            bool taken=false;
            for(const Player& player : players) {
                taken=taken || owns_relic(player, r);
            }
            if(!taken) {
                pool.push_back(r);
            }
        }
        if(pool.empty()) {
            return;
        }
        const std::size_t pick=pool[std::uniform_int_distribution<std::size_t>(0, pool.size()-1)(env.rng)];
        const RelicData& data=installed_relics()[pick];
        if(*env.coins<data.price || !env.confirm_purchase(owner, data.name, data.price)) {
            return;
        }
        if(give_relic(owner, pick)) {
            *env.coins-=data.price;
        }
    }

    bool contains_kind(const RelicData& relic, EffectKind kind) {
        for(const RelicTrigger& trigger : relic.triggers) {
            for(const EffectList& list : trigger.choices) {
                for(const Effect& effect : list) {
                    if(effect.kind==kind) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    bool is_rule(EffectKind kind) {
        switch (kind) {
            case EffectKind::RetainEnergy:
            case EffectKind::CapHP:
            case EffectKind::NoCurses:
            case EffectKind::NoGoldObtain:
            case EffectKind::NoPotions:
            case EffectKind::NoRest:
            case EffectKind::NoSmith:
            case EffectKind::NoPathRestriction:
                return true;
            default:
                return false;
        }
    }

    bool is_not_in_combat(EffectKind kind) {
        switch(kind) {
            case EffectKind::Upgrade:
            case EffectKind::RemoveCard:
            case EffectKind::Transform:
            case EffectKind::CardReward:
            case EffectKind::RareCardReward:
            case EffectKind::ObtainRelic:
            case EffectKind::GainCurse:
                return true;
            default:
                return false;
        }
    }

    void run_relic_effect(const Effect& effect, Player& owner, std::size_t slot, int target_index, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, const RelicContext& context) {
        const int amount=effect.amount.value();
        const int repeat=std::max(effect.repeat.value(), 1);
        switch (effect.kind) {
            case EffectKind::Scry:
                scry(owner, amount, env);
                return;
            case EffectKind::BuyRandomPotion:
                offer_purchase(owner, true, env, players);
                return;
            case EffectKind::BuyRandomRelic:
                offer_purchase(owner, false, env, players);
                return;
            case EffectKind::DiscardRelic:
                owner.relics[slot].discard=true;
                return;
            case EffectKind::AddUse:
                if(++owner.relics[slot].charges>=amount) {
                    owner.relics[slot].discard=true;
                }
                return;
            case EffectKind::RetainAnyCard:
                owner.retain_hand=true;
                return;
            case EffectKind::RetainBlock:
                owner.retain_block_once=true;
                return;
            case EffectKind::AddAttackDamage:
                owner.attack_bonus+=amount*repeat;
                return;
            case EffectKind::GainCoin:
                if(env.coins && !has_relic_rule(owner, EffectKind::NoGoldObtain)) {
                    *env.coins+=amount*repeat;
                }
                return;
            case EffectKind::RerollDie:
                reroll_die(enemies, env);
                return;
            case EffectKind::AddValueToDie:
                shift_die(enemies, env, amount);
                return;
            case EffectKind::SubValueToDie:
                shift_die(enemies, env, -amount);
                return;
            case EffectKind::TriggerDieRelic: {
                const int face=amount>0 ? amount : g_round_die;
                if(face<1 || face>6) {
                    return;
                }
                std::vector<std::size_t> candidates;
                for(std::size_t s=0; s<owner.relics.size(); ++s) {
                    if(s==slot) {
                        continue;
                    }
                    const RelicData& other= data_of(owner.relics[s]);
                    if(contains_kind(other, EffectKind::TriggerDieRelic)) {
                        continue;
                    }
                    for(const RelicTrigger& trigger : other.triggers) {
                        if(trigger.event==RelicEvent::Dice && (trigger.dice_mask & (1u<<face))) {
                            candidates.push_back(s);
                            break;
                        }
                    }
                }
                if(candidates.empty()) {
                    return;
                }
                std::size_t pick=0;
                if(candidates.size()>1 && env.choose_relic) {
                    const std::size_t answer=env.choose_relic(owner,candidates);
                    if(std::find(candidates.begin(), candidates.end(), answer)!=candidates.end()) {
                        pick=static_cast<std::size_t>(std::find(candidates.begin(), candidates.end(), answer)-candidates.begin());
                    }
                }
                fire_dice_triggers_of(owner, candidates[pick], face, players, enemies, env);
                return;
            }
            default:
                break;
        }
        if(is_not_in_combat(effect.kind)) {
            if(context.run) {
                run_deck_effect(effect, owner, slot, context, *context.run);
            }
            return;
        }
        if(is_rule(effect.kind)) {
            return;
        }
        Effect plain=effect;
        plain.prefix=Prefix::None;
        if(target_index>=0 && needs_target_choice(effect.target)) {
            apply_effects({plain}, owner.combatant, players, enemies, target_index, env);
        }
        else {
            run_owner_effect(plain, owner, players, enemies, env);
        }
    }

    void run_trigger(Player& owner, std::size_t slot, const RelicTrigger& trigger, int target_index, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, const RelicContext& context=NO_CONTEXT) {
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
                run_relic_effect(effect, owner, slot, target_index, players, enemies, env, context);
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

    bool uses_left(const RelicState& state, std::size_t t, const RelicTrigger& trigger) {
        if(trigger.uses<=0) {
            return true;
        }
        if(trigger.scope==RelicScope::Combat) {
            return state.used_combat[t]<trigger.uses;
        }
        if(trigger.scope==RelicScope::Room) {
            return state.used_room[t]<trigger.uses;
        }
        return true;
    }

    bool is_die_change(EffectKind kind) {
        return kind==EffectKind::RerollDie || kind==EffectKind::AddValueToDie || kind==EffectKind::SubValueToDie;
    }

    void size_counters(RelicState& state) {
        const std::size_t count= data_of(state).triggers.size();
        state.used_combat.assign(count, 0);
        state.used_room.assign(count, 0);
    }

    bool conditions_hold(const RelicTrigger& trigger, const Player& owner, const RelicContext& context) {
        if(trigger.no_block && owner.combatant.block>0) {
            return false;
        }
        if(trigger.hp_below>0 && owner.combatant.hp>=trigger.hp_below) {
            return false;
        }
        if(trigger.strike && !context.strike) {
            return false;
        }
        if(trigger.cost_zero && !context.cost_zero) {
            return false;
        }
        return true;
    }
} //namespace

bool owns_relic(const Player& player, std::size_t relic) {
    for(const RelicState& state : player.relics) {
        if(state.relic==relic) {
            return true;
        }
    }
    return false;
}

bool give_relic(Player& player, std::size_t relic) {
    if(relic>=installed_relics().size() || owns_relic(player, relic)) {
        return false;
    }
    RelicState state;
    state.relic=relic;
    size_counters(state);
    player.relics.push_back(state);
    for(const RelicTrigger& trigger : installed_relics()[relic].triggers) {
        if(trigger.event!=RelicEvent::Always) {
            continue;
        }
        for(const EffectList& list : trigger.choices) {
            for(const Effect& effect : list) {
                if(effect.kind==EffectKind::RetainEnergy) {
                    player.retain_energy=true;
                }
                if(effect.kind==EffectKind::CapHP) {
                    const int cap=effect.amount.value();
                    player.hp_cap=player.hp_cap==0 ? cap : std::min(player.hp_cap, cap);
                }
            }
        }
    }
    if(player.hp_cap>0) {
        player.combatant.hp=std::min(player.combatant.hp, player.hp_cap);
    }
    return true;
}

bool has_relic_rule(const Player& player, EffectKind kind) {
    for(const RelicState& state : player.relics) {
        for(const RelicTrigger& trigger : data_of(state).triggers) {
            if(trigger.event!=RelicEvent::Always) {
                continue;
            }
            for(const EffectList& list : trigger.choices) {
                for(const Effect& effect : list) {
                    if(effect.kind==kind) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void begin_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    for(Player& player : players) {
        for(RelicState& state : player.relics) {
            size_counters(state);
        }
        player.retain_hand=false;
        player.retain_block_once=false;
        player.attack_bonus=0;
    }
    for(Player& player : players) {
        fire_relics(RelicEvent::StartCombat, player, players, enemies, env);
    }
    enforce_hp_caps(players);
    process_deaths(players, enemies, env);
}

void finish_combat_relics(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    for(Player& player : players) {
        fire_relics(RelicEvent::EndCombat, player, players, enemies, env);
    }
    enforce_hp_caps(players);
}

void reset_room_relics(std::vector<Player>& players) {
    for(Player& player : players) {
        for(RelicState& state : player.relics) {
            std::fill(state.used_room.begin(), state.used_room.end(), 0);
        }
    }
}

void fire_relics(RelicEvent event, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, const RelicContext& context) {
    if(owner.combatant.hp<=0) {
        return;
    }
    const std::size_t none=static_cast<std::size_t>(-1);
    for(std::size_t slot=0; slot<owner.relics.size(); ++slot) {
        if(context.only_slot!=none && context.only_slot!=slot) {
            continue;
        }
        const RelicData& data= data_of(owner.relics[slot]);
        for(std::size_t t=0; t<data.triggers.size(); ++t) {
            const RelicTrigger& trigger=data.triggers[t];
            RelicState& state=owner.relics[slot];
            if(state.discard || trigger.event!=event || !conditions_hold(trigger, owner, context) || !uses_left(state, t, trigger)) {
                continue;
            }
            ++state.used_combat[t];
            ++state.used_room[t];
            run_trigger(owner, slot, trigger, -1, players, enemies, env, context);
        }
    }
    purge_relics(owner);
}

void enforce_hp_caps(std::vector<Player>& players) {
    for(Player& player : players) {
        if(player.hp_cap>0 && player.combatant.hp>player.hp_cap) {
            player.combatant.hp=player.hp_cap;
        }
    }
}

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

bool has_dice_relics(const std::vector<Player>& players) {
    for(const Player& player : players) {
        for(const RelicState& state : player.relics) {
            for(const RelicTrigger& trigger : data_of(state).triggers) {
                if(trigger.event==RelicEvent::Dice) {
                    return true;
                }
            }
        }
    }
    return false;
}

RelicResult can_use_relic(const Player& player, std::size_t slot, const Env& env) {
    if(slot>=player.relics.size()) {
        return RelicResult::InvalidSlot;
    }
    const RelicState& state=player.relics[slot];
    const RelicData& data= data_of(state);
    for(std::size_t t=0; t<data.triggers.size(); ++t) {
        const RelicTrigger& trigger=data.triggers[t];
        if(trigger.event!=RelicEvent::None) {
            continue;
        }
        if(!uses_left(state, t, trigger)) {
            return RelicResult::NoUsesLeft;
        }
        bool playable=false;
        bool die_change=false;
        for(const EffectList& list : trigger.choices) {
            for(const Effect& effect : list) {
                if(!is_not_in_combat(effect.kind)) {
                    playable=true;
                }
                if(is_die_change(effect.kind)) {
                    die_change=true;
                }
            }
        }
        if(!playable) {
            return RelicResult::NotYet;
        }
        if(die_change && !die_is_open(env)) {
            return RelicResult::ConditionNotMet;
        }
        return RelicResult::Ok;
    }
    return RelicResult::NotActivated;
}

RelicResult use_relic(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, std::size_t slot, int target_index, const Env& env) {
    const RelicResult usable= can_use_relic(source, slot, env);
    if(usable!=RelicResult::Ok) {
        return usable;
    }
    const RelicData& data=data_of(source.relics[slot]);
    std::size_t t=0;
    while(data.triggers[t].event!=RelicEvent::None) {
        ++t;
    }
    const RelicTrigger& trigger=data.triggers[t];
    for(const EffectList& list : trigger.choices) {
        for(const Effect& effect : list) {
            if(effect.prefix!=Prefix::None || !needs_target_choice(effect.target) || is_not_in_combat(effect.kind)) {
                continue;
            }
            if(target_index<0) {
                return RelicResult::MissingTarget;
            }
            if(resolve_targets(effect.target, source.combatant, players, enemies, target_index).empty()) {
                return RelicResult::InvalidTarget;
            }
        }
    }
    ++source.relics[slot].used_combat[t];
    ++source.relics[slot].used_room[t];
    run_trigger(source, slot, trigger, target_index, players, enemies, env);
    enforce_hp_caps(players);
    process_deaths(players, enemies, env);
    return RelicResult::Ok;
}

void purge_relics(Player& player) {
    player.relics.erase(std::remove_if(player.relics.begin(), player.relics.end(), [](const RelicState& state){
        return state.discard;
    }), player.relics.end());
}

bool die_is_open(const Env& env) {
    return env.die && env.die->open && env.die->value>0;
}

void reroll_die(std::vector<Enemy>& enemies, const Env& env) {
    if(!die_is_open(env)) {
        return;
    }
    env.die->value=std::uniform_int_distribution<int>(1, 6)(env.rng);
    choose_intents(enemies, env.rng, env.die->value);
}

void shift_die(std::vector<Enemy>& enemies, const Env& env, int delta) {
    if(!die_is_open(env)) {
        return;
    }
    env.die->value=std::clamp(env.die->value+delta, 1, 6);
    choose_intents(enemies, env.rng, env.die->value);
}
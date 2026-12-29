//
// Created by gotta-franco on 12/4/26.
//
#include <algorithm>
#include <string>
#include "game/rules/play.hpp"
#include "game/model/card.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/events.hpp"
#include "game/rules/relics.hpp"
#include <cstddef>

PlayResult can_play(const Player& player, int hand_index) {
    const std::vector<CardInstance>& hand=player.deck.hand();
    if (hand_index<0 || static_cast<std::size_t>(hand_index)>=hand.size()) {
        return PlayResult::InvalidCard;
    }
    const CardInstance& card=hand[static_cast<std::size_t>(hand_index)];
    if (get_card_def(card.id).keywords.unplayable) {
        return PlayResult::Unplayable;
    }
    if(get_card_def(card.id).play_condition==PlayCondition::AllAttackHand) {
        for(const CardInstance& other : hand) {
            if(get_card_def(other.id).type!=CardType::Attack) {
                return PlayResult::ConditionNotMet;
            }
        }
    }
    if(effective_cost(player, card)>player.energy) {
        return PlayResult::NotEnoughEnergy;
    }
    return PlayResult::Ok;
}

int effective_cost(const Player& player, const CardInstance& card) {
    const CardVariant& variant= get_variant(card);
    int cost=variant.cost;
    if(card.free) {
        return 0;
    }
    if(player.corruption && get_card_def(card.id).type==CardType::Skill) {
        return 0;
    }
    if(!player.combatant.lost_hp) {
        return cost;
    }
    for(const Effect& effect : card_effects(card)) {
        if(effect.kind==EffectKind::Cost && effect.prefix==Prefix::IfLostHP) {
            cost=effect.amount.value();
        }
    }
    return cost;
}

PlayResult play_card(
        Player& source,
        std::vector<Player>& players,
        std::vector<Enemy>& enemies,
        int hand_index,
        int target_index,
        const Env& env)
{
    const PlayResult playable=can_play(source, hand_index);
    if (playable!=PlayResult::Ok) {
        return playable;
    }
    const std::size_t index=static_cast<std::size_t>(hand_index);
    const CardInstance& card=source.deck.hand()[index];
    const CardVariant& variant=get_variant(card);
    const std::vector<Effect> effects= card_effects(card);
    const bool cost_zero=variant.cost_kind!=CardCost::Kind::X && effective_cost(source, card)==0;
    const CardType card_type= get_card_def(card.id).type;
    RelicContext relic_context;
    relic_context.strike= get_card_def(card.id).name.find("Strike")!=std::string::npos;
    relic_context.cost_zero=cost_zero;
    //Check target BEFORE paying anything
    for (const Effect& effect : effects) {
        const bool now=effect.prefix==Prefix::None || effect.prefix==Prefix::IfKill || effect.prefix==Prefix::IfLostHP;
        if (!now || !needs_target_choice(effect.target)) {
            continue;
        }
        if (target_index<0) {
            return PlayResult::MissingTarget;
        }
        if (resolve_targets(effect.target, source.combatant, players, enemies, target_index).empty()) {
            return PlayResult::InvalidTarget;
        }
    }
    int x=0;
    if(variant.cost_kind==CardCost::Kind::X) {
        x=source.energy;
        source.energy=0;
    }
    else {
        source.energy-= effective_cost(source, card);
    }
    const CardInstance played=source.deck.take_from_hand(index);
    const CardType type= get_card_def(played.id).type;
    ++source.cards_played;
    if(card_type==CardType::Attack) {
        fire_relics(RelicEvent::OnAttackPlay, source, players, enemies, env, relic_context);
    }
    const int bonus=source.attack_bonus;
    source.attack_bonus=0;
    source.combatant.strength+=bonus;
    apply_effects(effects, source.combatant, players, enemies, target_index, env, x);
    if(type==CardType::Attack && source.replay_attack) {
        source.replay_attack=false;
        apply_effects(effects, source.combatant, players, enemies, target_index, env, x);
    }
    if (type==CardType::Skill && source.replay_skill) {
        source.replay_skill=false;
        apply_effects(effects, source.combatant, players, enemies, target_index, env, x);
    }
    source.combatant.strength=std::max(0, source.combatant.strength-bonus);
    AfterPlay after_play=variant.after_play;
    if(source.corruption && type==CardType::Skill) {
        after_play=AfterPlay::Exhaust;
    }
    if(!card_resolved(source, played)) {
        switch (after_play) {
            case AfterPlay::Discard:
                source.deck.add_to_discard(played);
                break;
            case AfterPlay::Exhaust:
                exhaust_card(source, played, players, enemies, env);
                break;
            case AfterPlay::DrawTop:
                source.deck.add_to_draw_top(played);
                break;
        }
    }
    after_card_played(source, type, players, enemies, env);
    process_deaths(players, enemies, env);
    return PlayResult::Ok;
}